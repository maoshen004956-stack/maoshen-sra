// SPDX-License-Identifier: AGPL-3.0-only
#include "Player.h"
namespace jam {
Player::Player():Thread("MaoJam MIDI"){}
Player::~Player(){
    if(piano)piano->stop();
    if(ctrl)ctrl->stop();
    device.removeAudioCallback(this); device.closeAudioDevice();
    stopThread(2000);silenceOut();
}
void Player::start(){
    if(!isThreadRunning())startThread();
    device.removeAudioCallback(this);
   #if JUCE_IOS
    error=device.initialiseWithDefaultDevices(0,2);
    if(error.isEmpty()){
        auto setup=device.getAudioDeviceSetup();
        if(setup.bufferSize>256){
            setup.bufferSize=256;
            if(device.setAudioDeviceSetup(setup,true).isNotEmpty() && device.getCurrentAudioDevice()==nullptr)
                error=device.initialiseWithDefaultDevices(0,2);
        }
    }
   #else
    // Initialise JUCE's output-only manager even if the saved USB device is gone.
    AudioDeviceManager::AudioDeviceSetup setup;
    setup.outputDeviceName=settings.audioOutput;
    setup.bufferSize=256;
    setup.useDefaultInputChannels=false;
    error=device.initialise(0,2,nullptr,false,{},&setup);
    if(error.isNotEmpty())error=device.initialiseWithDefaultDevices(0,2);
    checkOutput(true);
   #endif
    device.addAudioCallback(this);
    selectPorts();
}
#if !JUCE_IOS
StringArray Player::outputNames(bool rescan){
    if(auto* type=device.getCurrentDeviceTypeObject()){
        if(rescan)type->scanForDevices();
        return type->getDeviceNames(false);
    }
    return {};
}
String Player::systemOutput() const {
    if(auto* type=device.getCurrentDeviceTypeObject())
        return type->getDeviceNames(false)[type->getDefaultDeviceIndex(false)];
    return {};
}
String Player::activeOutput() const {
    auto* d=device.getCurrentAudioDevice();
    return d && d->isOpen() && d->isPlaying()?device.getAudioDeviceSetup().outputDeviceName:String();
}
int Player::outputChannels() const {
    auto* d=device.getCurrentAudioDevice();
    return d?d->getOutputChannelNames().size():0;
}
int Player::activePair() const {
    auto* d=device.getCurrentAudioDevice();
    return d?jmax(0,d->getActiveOutputChannels().findNextSetBit(0))/2:0;
}
bool Player::openOutput(const String& name,int pair){
    if(name.isEmpty() || pair<0 || pair>511)return false;
    const auto previous=device.getAudioDeviceSetup();
    const bool same=activeOutput()==name;
    if(same && pair==activePair())return true;
    if(same && pair>0 && pair*2+1>=outputChannels())return false;
    AudioDeviceManager::AudioDeviceSetup setup;
    setup.outputDeviceName=name;
    setup.useDefaultInputChannels=false;
    setup.useDefaultOutputChannels=false;
    setup.outputChannels.setRange(pair*2,2,true);
    // Keep the new interface's own sample rate. Do not carry the old clock across.
    setup.sampleRate=same?previous.sampleRate:0;
    setup.bufferSize=same?previous.bufferSize:256;
    switching=true;
    if(activeOutput().isEmpty())device.closeAudioDevice();
    bool ok=device.setAudioDeviceSetup(setup,false).isEmpty() && activeOutput()==name
              && activePair()==pair && (pair==0 || pair*2+1<outputChannels());
    if(!ok){
        device.closeAudioDevice();
        if(previous.outputDeviceName.isNotEmpty())device.setAudioDeviceSetup(previous,false);
        if(activeOutput().isEmpty())device.initialiseWithDefaultDevices(0,2);
    }
    switching=false;
    error=activeOutput().isEmpty()?String::fromUTF8("没有可用的音频输出"):String();
    if(error.isNotEmpty())panic();
    return ok;
}
bool Player::selectOutput(const String& name,int pair){
    const auto target=name.isEmpty()?systemOutput():name;
    if(!outputNames().contains(target) || !openOutput(target,pair))return false;
    settings.audioOutput=name;
    settings.pairDevice=target;
    settings.outputPair=pair;
    lastTarget=target;
    error.clear();
    return true;
}
void Player::checkOutput(bool retry){
    // Run on the message thread. JUCE detects hot-plug changes, but CoreAudio
    // can also change its default while the old interface stays connected.
    const auto names=outputNames();
    const auto target=names.contains(settings.audioOutput)?settings.audioOutput:systemOutput();
    const bool changed=target!=lastTarget;
    lastTarget=target;
    if(target.isEmpty()){
        error=String::fromUTF8("没有可用的音频输出");
        return;
    }
    const int pair=settings.pairDevice==target?settings.outputPair:0;
    if(retry || changed || (error.isEmpty() && activeOutput().isEmpty())){
        if(!openOutput(target,pair) && pair>0)openOutput(target,0);
    }
    if(activeOutput().isNotEmpty())error.clear();
}
#endif
void Player::silenceOut(){
    const ScopedLock lock(outLock);
    if(out)for(int i=1;i<=16;i++){
        out->sendMessageNow(MidiMessage::controllerEvent(i,64,0));
        out->sendMessageNow(MidiMessage::allSoundOff(i));
    }
}
void Player::selectPorts(){
    if(piano)piano->stop();
    if(ctrl)ctrl->stop();
    piano.reset();ctrl.reset();
    portError.clear();
    if(settings.input.isNotEmpty()){
        piano=MidiInput::openDevice(settings.input,this);
        if(!piano)portError=String::fromUTF8("键盘未连接");
    }
    if(settings.control.isNotEmpty() && settings.control!=settings.input){
        ctrl=MidiInput::openDevice(settings.control,this);
        if(!ctrl)portError=String::fromUTF8("控制器未连接");
    }
    sending=false;
    {
        const ScopedLock lock(outLock); silenceOut();
        out.reset();
        if(settings.output.isNotEmpty()) {
            out=MidiOutput::openDevice(settings.output);
            if(!out)portError=String::fromUTF8("输出端口未连接");
        }
        sending=out!=nullptr;
    }
    panic();
    if(piano)piano->start();
    if(ctrl)ctrl->start();
}
void Player::run(){
    while(!threadShouldExit()){
        {
            const ScopedLock lock(outLock);
            Event e;
            while(output.pop(e)){
                if(out){
                    uint8 data[]={(uint8)e.s,(uint8)e.n,(uint8)e.v};
                    out->sendMessageNow(MidiMessage(data, MidiMessage::getMessageLengthFromFirstByte(data[0]),0.0));
                }
            }
            if(flush.exchange(false))silenceOut();
        }
        wait(sending.load()?1:40);
    }
}
void Player::handleIncomingMidiMessage(MidiInput* src,const MidiMessage& msg){
    if(msg.getRawDataSize()>3 || msg.getRawDataSize()<=0)return;
    const auto* d=msg.getRawData();
    if(d[0]>=0xf0 && d[0]!=0xfa && d[0]!=0xfb && d[0]!=0xfc)return;
    const ScopedLock lock(producer);
    if(!input.push({d[0],msg.getRawDataSize()>1?d[1]:0,msg.getRawDataSize()>2?d[2]:0,
                    src==ctrl.get()?2:(ctrl?0:1)}))overrun=true;
    midiActivity=true;
}
void Player::audioDeviceAboutToStart(AudioIODevice* dev){
    SpinLock::ScopedLockType lock(gate);
    rate=dev->getCurrentSampleRate();
    if(engine)engine->prepare(rate);
    if(deck)deck->prepare(rate);
}
void Player::audioDeviceStopped(){
   #if !JUCE_IOS
    if(switching.load())return;
   #endif
    panic();
}
void Player::syncSettings(){
    bindings=settings.map;
    if(deck) {
        deck->synth->mix(0,settings.level[0]);
        deck->synth->effects(settings.verb,settings.chorus);
    }
    if(!engine)return;
    for(int i=0;i<5;i++)engine->mix(i,settings.level[i]);
    engine->effects(settings.verb,settings.chorus);
    if(engine->status().melody_patch!=settings.patch) engine->patch(settings.patch);
    engine->split(settings.split);
}
void Player::install(std::unique_ptr<Engine> e,int bpm){
    e->prepare(rate);
    e->setMidiOut([](void* ptr,int s,int n,int v){
        auto& p=*static_cast<Player*>(ptr);
        if(s>=0x80 && s<0xf0 && p.sending && !p.output.push({s,n,v,0}))p.flush=true;
    },this);
    {
        SpinLock::ScopedLockType lk(gate);
        engine.swap(e); snapshot={};flush=true;syncSettings();
        if(bpm>0)engine->tempo(bpm);
        snapshot.status=engine->status();
    }
}
void Player::setSongPage(bool enabled) {
    SpinLock::ScopedLockType lk(gate);
    if(songPage==enabled) return;
    if(enabled && engine) {engine->panic();snapshot.status=engine->status();snapshot.peak=0;flush=true;}
    if(!enabled && deck) deck->play(false);
    songPage=enabled;
}
bool Player::instrument(int track,int key) {
    SpinLock::ScopedLockType lk(gate);
    return deck && deck->synth->setInstrument(track,key);
}
void Player::trackGain(int track,float gain) {
    SpinLock::ScopedLockType lk(gate);
    if(deck)deck->synth->setTrackGain(track,gain);
}
void Player::clickGain(float gain) {
    SpinLock::ScopedLockType lk(gate);
    if(deck)deck->synth->setClickGain(gain);
}
SongStatus Player::songStatus() {
    SpinLock::ScopedLockType lk(gate);
    return deck?deck->state:SongStatus{};
}
void Player::installSong(std::unique_ptr<SongDeck> prepared,bool keepPosition,bool autoplay) {
    prepared->prepare(rate);
    prepared->synth->mix(0,settings.level[0]);
    prepared->synth->effects(settings.verb,settings.chorus);
    // Leave the previous bank alive until the new one is ready. Its destruction
    // happens after releasing the audio gate, on the message thread.
    SpinLock::ScopedLockType lk(gate);
    if(deck) {
        prepared->state.repeat=deck->state.repeat;
        if(keepPosition) {
            prepared->setSpeed(deck->state.speed);
            prepared->seek(deck->state.position);
            autoplay=deck->state.playing;
        }
    }
    deck.swap(prepared);
    deck->play(songPage && autoplay);
}
void Player::controlSong(int command,double time) {
    std::unique_ptr<SongDeck> discarded;
    SpinLock::ScopedLockType lk(gate);
    if(!deck) return;
    switch(command) {
        case SongBpm: deck->setBpm(time);break;
        case Toggle: deck->play(songPage && !deck->state.playing);break;
        case Stop: deck->play(false);deck->rewind();break;
        case Seek: deck->seek(time);break;
        case Repeat: deck->state.repeat=!deck->state.repeat;break;
        case Clear: discarded.swap(deck);break;
    }
}
void Player::apply(){SpinLock::ScopedLockType lk(gate);syncSettings();}
State Player::get(){SpinLock::ScopedLockType lk(gate);return snapshot;}
void Player::cmd(int i){SpinLock::ScopedLockType lk(gate);if(engine)engine->command(i);}
void Player::transport(int i){SpinLock::ScopedLockType lk(gate);if(engine)operate(i);}
void Player::play(bool on){transport(on?0:1);}
void Player::pad(int r,int t,int b){SpinLock::ScopedLockType lk(gate);if(engine)engine->chord(r,t,b);}
void Player::note(int k,int v){SpinLock::ScopedLockType lk(gate);if(engine)engine->solo(k,v);}
void Player::setTempo(int t){SpinLock::ScopedLockType lk(gate);if(engine){engine->tempo(t);snapshot.status=engine->status();}}
void Player::loop(int bars){SpinLock::ScopedLockType lk(gate);if(engine)engine->loop(bars);}
void Player::panic(){
    SpinLock::ScopedLockType lk(gate);
    if(engine)engine->panic();
    if(deck)deck->play(false);
    flush=true;for(auto& h:held)h=false;
}
void Player::operate(int i){
    if(i==0){if(!engine->status().playing)engine->command(0);}
    else if(i==1)engine->command(1);
    else if(i>=2 && i<=9)engine->command(i+6);
    else if(i==10)engine->loop(-1);
    else if(i==11)engine->loop(engine->loopInfo().mode==2?-2:0);
}
void Player::audioDeviceIOCallbackWithContext(const float* const*,int,float* const* o,int channels,int frames,const AudioIODeviceCallbackContext&){
    for(int c=0;c<channels;c++)if(o[c])FloatVectorOperations::clear(o[c],frames);
    SpinLock::ScopedTryLockType lk(gate);
    if(!lk.isLocked() || !channels || !o[0])return;
    if(songPage){
        Event ignored;
        while(input.pop(ignored)) {}
        if(deck) {
            float scratch[512];
            for(int i=0;i<frames;i+=512)
                deck->render(o[0]+i,channels>1 && o[1]?o[1]+i:scratch,jmin(512,frames-i));
        }
        return;
    }
    if(!engine) return;
    if(overrun.exchange(false)){engine->panic();flush=true;}
    Event e;
    while(input.pop(e)){
        if(e.s>=240){operate(e.s==252?1:0);continue;}
        bool hit=false;
        const int kind=e.s&240;
        if(e.control && (kind==128 || kind==144 || kind==176)){
            bool down=kind!=128 && e.v>0;
            if(down){
                const int slot=learn.exchange(-1);
                if(slot>=0){
                    learned.store((slot<<16)|(e.s<<8)|e.n);
                    continue;
                }
            }
            for(int k=0;k<12;k++){
                if(!bindings[k].matches(kind==128?e.s+16:e.s,e.n))continue;
                if(down && !held[k])operate(k);
                held[k]=down;hit=true;break;
            }
        }
        if(!hit && e.control!=2)engine->midi(e.s,e.n,e.v);
    }
    float temp[512];
    for(int i=0;i<frames;i+=512)engine->render(o[0]+i,channels>1 && o[1]?o[1]+i:temp,jmin(512,frames-i));
    snapshot.peak=jmax(snapshot.peak*0.92f,FloatVectorOperations::findMinAndMax(o[0],frames).getEnd());
    snapshot.status=engine->status();snapshot.loop=engine->loopInfo();snapshot.samples+=frames;
}
}
