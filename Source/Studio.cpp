// SPDX-License-Identifier: AGPL-3.0-only
#include "Studio.h"
#include "Cloud.h"
#if JUCE_MAC || JUCE_IOS
#include <CoreFoundation/CoreFoundation.h>
#endif
namespace jam {
#if JUCE_IOS
std::unique_ptr<Component> makeRoutePicker();
String currentRouteName();
#endif
namespace {
const Colour paper(0xfff3f1e9), ink(0xff182b28), sub(0xff64716b), mint(0xffbcf5d4),
    hot(0xffef552f), ghost(0xffe6e6dd), white(0xfffffef9), dark(0xff122925), dim(0xff91a99f);
constexpr int mid=Justification::centred, end=Justification::centredRight;
const StringArray roots={"C","D♭"_u,"D","E♭"_u,"E","F","F♯"_u,"G","A♭"_u,"A","B♭"_u,"B"};
const StringArray deg={"1","♭2"_u,"2","♭3"_u,"3","4","♯4"_u,"5","♭6"_u,"6","♭7"_u,"7"};
const StringArray types={"","6","7","maj7","9","add9","maj9","sus4","7sus4","m","m6","m7","m9","madd9","msus4","m7sus4","aug","dim","dim7","m7♭5"_u,"sus","7sus","7♭9"_u,"7♯9"_u,"13","7♯11"_u,"7♭13"_u};
const StringArray mapping={"播放"_u,"停止"_u,"Fill A","Fill B","Fill C","Fill D","Main A","Main B","Main C","Main D","开始循环"_u,"结束循环"_u};
const StringArray presets={"流行"_u,"爵士"_u,"自定义"_u};
const char* shortcuts="1234qwerasdfzxcv5678";
String symbol(Pad p,int key,bool n=false){
    auto spell=[&](int r){return n?deg[r]:roots[(r+key+12)%12];};
    return spell(p.root)+types[p.type]+(p.bass>=0 && p.bass!=p.root?"/"+spell(p.bass):String());
}
String nativeChord(String c){return c.replace("m75b","m7♭5"_u).replace("b9","♭9"_u).replace("#9","♯9"_u).replace("#11","♯11"_u).replace("b13","♭13"_u);}
String program(int i){
    static const StringArray names=StringArray::fromTokens("Grand Piano|Bright Piano|E. Grand|Honky Tonk|Rhodes|Chorus EP|Harpsichord|Clavinet|Celesta|Glockenspiel|Music Box|Vibraphone|Marimba|Xylophone|Tubular Bells|Dulcimer|Drawbar Organ|Percussive Organ|Rock Organ|Church Organ|Reed Organ|Accordion|Harmonica|Bandoneon|Nylon Guitar|Steel Guitar|Jazz Guitar|Clean Guitar|Muted Guitar|Overdrive|Distortion|Harmonics|Upright Bass|Finger Bass|Pick Bass|Fretless|Slap Bass 1|Slap Bass 2|Synth Bass 1|Synth Bass 2|Violin|Viola|Cello|Contrabass|Tremolo Strings|Pizzicato|Harp|Timpani|Strings 1|Strings 2|Synth Strings 1|Synth Strings 2|Choir Aahs|Voice Oohs|Synth Voice|Orchestra Hit|Trumpet|Trombone|Tuba|Muted Trumpet|French Horn|Brass|Synth Brass 1|Synth Brass 2|Soprano Sax|Alto Sax|Tenor Sax|Baritone Sax|Oboe|English Horn|Bassoon|Clarinet|Piccolo|Flute|Recorder|Pan Flute|Blown Bottle|Shakuhachi|Whistle|Ocarina|Square Lead|Saw Lead|Calliope|Chiff|Charang|Voice Lead|Fifths|Bass Lead|New Age|Warm Pad|Polysynth|Choir Pad|Bowed Pad|Metallic|Halo|Sweep|Rain|Soundtrack|Crystal|Atmosphere|Brightness|Goblins|Echoes|Sci-Fi|Sitar|Banjo|Shamisen|Koto|Kalimba|Bagpipe|Fiddle|Shanai|Tinkle Bell|Agogo|Steel Drums|Woodblock|Taiko|Melodic Tom|Synth Drum|Reverse Cymbal|Fret Noise|Breath Noise|Seashore|Bird Tweet|Telephone|Helicopter|Applause|Gunshot","|","");
    return names[i];
}
R cell(R r,int ix,int count,int gap=6){
    int dx=(r.getWidth()+gap)*ix/count;
    return {r.getX()+dx,r.getY(),(r.getWidth()+gap)*(ix+1)/count-dx-gap,r.getHeight()};
}
R row(R r,int i,int n,int gap=6){
    int dy=(r.getHeight()+gap)*i/n;
    return {r.getX(),r.getY()+dy,r.getWidth(),(r.getHeight()+gap)*(i+1)/n-dy-gap};
}
bool writeState(File file,var v){
    TemporaryFile t(file);
    return t.getFile().replaceWithText(JSON::toString(v)) && t.overwriteTargetFileWithTemporary();
}
}
Studio::Studio(File assets,File data):root(assets),home(data),library(assets,data){
    setWantsKeyboardFocus(true);setOpaque(true);
    logo=ImageFileFormat::loadFrom(root.getChildFile("Legal/Mark.png"));
    addChildComponent(search);
    search.setTextToShowWhenEmpty("搜索名称"_u,sub);
    search.setColour(TextEditor::backgroundColourId,white);search.setColour(TextEditor::textColourId,ink);
    search.setColour(TextEditor::focusedOutlineColourId,hot);search.setColour(TextEditor::highlightColourId,dim);
    search.setFont(Font(FontOptions(16.f)));search.setIndents(8,6);
    search.onTextChange=[this]{scroll=0;repaint();};
    search.onReturnKey=[this]{grabKeyboardFocus();};
    search.onEscapeKey=[this]{search.clear();grabKeyboardFocus();};
    addChildComponent(cloudSearch);
    cloudSearch.setTextToShowWhenEmpty("曲名、艺人、风格或编号"_u,sub);
    cloudSearch.setInputRestrictions(96);
    cloudSearch.setFont(Font(FontOptions(16.f)));
    cloudSearch.setColour(TextEditor::backgroundColourId,white);
    cloudSearch.setColour(TextEditor::textColourId,ink);
    cloudSearch.onReturnKey=[this]{cloudFind();};
    cloudSearch.onEscapeKey=[this]{cloudOpen(false);};
    initPads(1);custom=pads;
    loadState(JSON::parse(home.getChildFile("session.json")),true);
    auto openDevices=[weak=SafePointer<Studio>(this)]{
        if(!weak || weak->connection)return;
        weak->player.start();
        weak->connection=std::make_unique<MidiDeviceListConnection>(MidiDeviceListConnection::make([weak]{
            MessageManager::callAsync([weak]{if(weak){weak->player.selectPorts();weak->repaint();}});
        }));
        weak->repaint();
    };
   #if JUCE_IOS
    routePicker=makeRoutePicker();
    addChildComponent(*routePicker);
    afterFirstPaint=std::move(openDevices);
   #else
    openDevices();
   #endif
    setSize(1110,740);startTimerHz(24);
}
Studio::~Studio(){stopTimer();connection.reset();save();pool.removeAllJobs(true,-1);}
void Studio::suspend(){clearFingers();save();if(!player.get().status.playing && !player.songStatus().playing)player.panic();}
void Studio::resume(){if(!connection)return;if(!player.device.getCurrentAudioDevice() || !player.device.getCurrentAudioDevice()->isPlaying())player.start();repaint();}
void Studio::visibilityChanged(){if(!isShowing())clearFingers();}
void Studio::focusLost(FocusChangeType){clearFingers();}
void Studio::initPads(int n){
    bank=n;
    if(n==2){pads=custom;return;}
    if(n==1)pads={{{0,3},{9,11},{2,11},{7,2},{4,11},{9,2},{2,12},{7,24},{5,3},{5,11},{0,6},{0,2},{1,18},{6,18},{11,19},{4,22},{7,4},{7,22},{7,23},{7,8}}};
    else pads={{{0,0},{7,0},{9,9},{5,0},{2,9},{4,9},{5,0,9},{7,2},{0,0,4},{7,0,11},{9,11},{5,3},{0,5},{7,7},{2,2},{4,2},{10,0},{5,9},{8,0},{7,8}}};
}
void Studio::trigger(int i){
    if(!player.ready()||i<0||i>=20)return;
    if(state.loop.mode==3){toast("正在回放和弦，关闭循环后可切换"_u);return;}
    which=i;auto p=pads[i];
    player.pad((p.root+key)%12,p.type,p.bass==-1?-1:(p.bass+key)%12);
    later();repaint();
}
void Studio::changeKey(int n){key=(n+12)%12;trigger(which);}
void Studio::changeBpm(int n){bpm=jlimit(20,250,n);player.setTempo(bpm);later();repaint();}
void Studio::togglePlay(){if(player.ready()){player.cmd(0);repaint();}}
void Studio::recording(){
    auto mode=player.get().loop.mode;
    if(mode==0){player.loop(bars);toast(bars==-1 && state.status.playing?"小节结束前再按一次完成录制"_u:"按下和弦垫开始录制"_u);}
    else player.loop(mode==2 && bars==-1?-2:0);
    repaint();
}
void Studio::toast(String s,int ms){message=s;expiry=Time::currentTimeMillis()+ms;repaint();}
void Studio::confirm(String title,String detail,Fn fn){
    auto options=MessageBoxOptions().withIconType(MessageBoxIconType::QuestionIcon).withTitle(title)
        .withMessage(detail).withButton("确认"_u,1).withButton("取消"_u,0).withAssociatedComponent(this);
    AlertWindow::showAsync(options,[weak=SafePointer<Studio>(this),fn](int code){if(weak && code==1)fn();});
}
var Studio::current(){
    auto* o=new DynamicObject;var v(o);auto& s=player.settings;
    auto put=[&](Identifier k,var x){o->setProperty(k,x);};
    put("songBank",songBank.id);put("version",1);put("style",style.id);put("font",font.id);put("bpm",bpm);put("key",key);put("bank",bank);put("pad",which);
    put("audioOutput",s.audioOutput);put("pairDevice",s.pairDevice);put("outputPair",s.outputPair);
    put("numbers",numbers);put("oct",oct);put("bars",bars);put("patch",s.patch);put("split",s.split);
    put("reverb",s.verb);put("chorus",s.chorus);put("input",s.input);put("output",s.output);put("control",s.control);
    Array<var> levels,customs,maps,likes;
    for(auto x:s.level)levels.add(x);
    for(auto x:custom)customs.add(x.root+16*x.type+512*(1+x.bass));
    for(auto x:s.map)maps.add((x.channel+1)*65536+x.kind*256+x.number+1);
    for(auto& x:fav)likes.add(x);
    put("levels",levels);put("pads",customs);put("map",maps);put("fav",likes);return v;
}
void Studio::save(){
    saveTime=0;saveTrackMix();
    if(!saving||style.id.isEmpty()||font.id.isEmpty())return;
    if(!writeState(home.getChildFile("session.json"),current()))toast("无法写入设置，请检查可用空间"_u);
}
void Studio::loadState(var v,bool first){
    auto& s=player.settings;
    auto pickItem=[&](bool isFont){auto i=library.find(v[isFont?"font":"style"].toString());
        if(i.id.isNotEmpty() && i.font==isFont)return i;
        for(auto& a:library.items)if(a.font==isFont && a.builtIn)return a;
        return Item{};};
    auto next=pickItem(false),sound=pickItem(true);
    if(!first && (v["style"].toString()!=next.id || v["font"].toString()!=sound.id)){
        toast("场景所用素材已移除，请重新导入"_u);return;
    }
    if(v.isObject() && int(v["version"])==1){
        key=jlimit(0,11,int(v["key"]));which=jlimit(0,19,int(v["pad"]));oct=jlimit(1,7,int(v["oct"]));
        s.patch=jlimit(0,127,int(v["patch"]));s.split=jlimit(0,108,int(v["split"]));bars=jlimit(-1,64,int(v["bars"]));if(!bars)bars=4;
        numbers=bool(v["numbers"]);s.verb=jlimit(0.f,1.f,float(v["reverb"]));s.chorus=jlimit(0.f,1.f,float(v["chorus"]));
        if(v["levels"].size()==5)for(int i=0;i<5;i++)s.level[i]=jlimit(0.f,1.f,float(v["levels"][i]));
        if(v["pads"].size()==20)for(int i=0;i<20;i++){
            int a=v["pads"][i];custom[i]={jlimit(0,11,a&15),jlimit(0,26,(a>>4)&31),jlimit(-1,11,(a>>9)-1)};
        }
        if(first){
            s.audioOutput=v["audioOutput"].toString();s.pairDevice=v["pairDevice"].toString();
            s.outputPair=jlimit(0,511,int(v["outputPair"]));
            s.input=v["input"].toString();s.output=v["output"].toString();s.control=v["control"].toString();
            if(v["map"].size()==12)for(int i=0;i<12;i++){int a=v["map"][i];s.map[i]={(a>>8)&255,(a&255)-1,(a>>16)-1};}
            if(auto* list=v["fav"].getArray())for(auto& k:*list)fav.addIfNotAlreadyThere(k.toString());
        }
        initPads(jlimit(0,2,int(v["bank"])));
    }
    if(first){style=next;font=sound;songBank=library.find(v["songBank"].toString());if(!songBank.font)songBank={};}
    load(next,sound,int(v["bpm"]),first);
}
void Studio::scene(bool store,int i){
    File f=home.getChildFile("scene-"+String(i)+".json");
    if(store){
        auto work=[this,f,i]{toast(writeState(f,current())?"已保存场景 "_u+String(i):"保存失败"_u);};
        if(f.existsAsFile())confirm("覆盖场景 "_u+String(i)+"？"_u,"将替换此位置保存的音色、和弦垫、风格和混音设置。"_u,work);else work();
    }else if(f.existsAsFile()&&!busy){loadState(JSON::parse(f),false);switchTo(0);}
    else toast("此场景尚未保存"_u);
}
#include "SongView.inc"
#include "CloudView.inc"
void Studio::load(Item next,Item sound,int tempo,bool first){
    if(busy)return;
    if(next.id.isEmpty()||sound.id.isEmpty()){toast("缺少内置资源，请检查安装包"_u);return;}
    busy=true;batchSize=0;
    auto weak=SafePointer<Studio>(this);
    auto prepared=std::make_shared<std::unique_ptr<Engine>>(std::make_unique<Engine>());
    pool.addJob([weak,prepared,next,sound,tempo,first]{
        MemoryBlock bytes;
        bool ok=loadVoice(**prepared,sound);
        ok=ok && next.file.getSize()<=8*1024*1024 && next.file.loadFileAsData(bytes)
            && (*prepared)->loadStyle(bytes.getData(),bytes.getSize());
        MessageManager::callAsync([weak,prepared,ok,next,sound,tempo,first]{
            if(!weak)return;
            auto& s=*weak.getComponent();s.busy=false;
            if(!ok){
                if(first && (!sound.builtIn||!next.builtIn)){s.loadState(var(),true);s.toast("素材不可用，已恢复内置预设"_u);}
                else s.toast("载入失败，请检查伴奏和音源文件"_u,5000);
                return;
            }
            s.clearFingers();s.style=next;s.font=sound;s.bpm=tempo>=20&&tempo<=250?tempo:next.bpm;
            s.player.install(std::move(*prepared),s.bpm);s.main=0;s.state=s.player.get();s.trigger(s.which);
            if(!first)s.toast("已载入  "_u+next.name+"   ·   "_u+sound.name);
            s.later();s.repaint();
        });
    });
}
void Studio::use(Item i){
    if(i.id.isEmpty() || busy)return;
    load(i.font?style:i,i.font?i:font,i.font?bpm:i.bpm);switchTo(0);
}
void Studio::filesDropped(const StringArray& files,int,int){
    if(files.size()==1 && page==5 && File(files[0]).hasFileExtension("mid;midi")){
        loadSong(URL(File(files[0])),songBank.font?songBank:font);return;
    }
    Array<URL> urls;for(auto& f:files)urls.add(URL(File(f)));processFiles(urls);
}
void Studio::pick(bool folder){
    if(busy)return;
    String extensions=String(Library::styleExtensions)+";"+Library::soundExtensions;
    String filter="*."+extensions.replace(";",";*.");
   #if JUCE_IOS
    filter="*";
   #endif
    chooser=std::make_unique<FileChooser>("导入伴奏风格或音源"_u,File(),filter,true,false,this);
    int flags=FileBrowserComponent::openMode|(folder?FileBrowserComponent::canSelectDirectories:FileBrowserComponent::canSelectFiles)|FileBrowserComponent::canSelectMultipleItems;
    chooser->launchAsync(flags,[weak=SafePointer<Studio>(this)](const FileChooser& c){
        if(weak && !c.getURLResults().isEmpty())weak->processFiles(c.getURLResults());
    });
}
void Studio::processFiles(Array<URL> urls,int op,String id){
    if(busy){toast("正在处理素材，请稍候"_u);return;}
    busy=true;batchSize=op ? -1 : urls.size();progress=std::make_shared<std::atomic<int>>(0);
    auto worker=std::make_shared<Library>(library);
    auto weak=SafePointer<Studio>(this);
    pool.addJob([weak,worker,urls,op,id,counter=progress,currentStyle=style.id,currentFont=font.id]{
        int count=0,failed=0;
        String failure;Item item;
        bool refresh=false;
        auto attempt=[&](Result r){if(r.failed()){++failed;failure=r.getErrorMessage();}else{
            count++;refresh=refresh||item.id==currentStyle||item.id==currentFont;}};
        if(op!=0){
            item=worker->find(id);
            if(op==1)attempt(worker->rollback(id));else attempt(worker->remove(id));
        }else {
            Array<URL> files;
            for(auto url:urls){
                auto f=url.getLocalFile();
                if(f.isDirectory()){
                    for(const auto& e:RangedDirectoryIterator(f,true,"*",File::findFiles|File::ignoreHiddenFiles,File::FollowSymlinks::no))
                        if(Library::supports(e.getFile()))files.add(URL(e.getFile()));
                }else files.add(url);
            }
            MessageManager::callAsync([weak,total=files.size()]{if(weak)weak->batchSize=jmax(1,total);});
            for(const auto& url:files){
                auto f=url.getLocalFile();
               #if JUCE_IOS
                auto in=url.createInputStream(URL::InputStreamOptions(URL::ParameterHandling::inAddress));
                auto dir=File::getSpecialLocation(File::tempDirectory).getChildFile(Uuid().toString());
                if(!in || !Library::supports(f) || !dir.createDirectory()){++(*counter);++failed;failure="无法打开所选文件"_u;continue;}
                f=dir.getChildFile(f.getFileName());
                {FileOutputStream stream(f);stream.writeFromInputStream(*in,96*1024*1024+1);stream.flush();}
               #endif
                attempt(worker->importFile(f,item));
               #if JUCE_IOS
                dir.deleteRecursively();
               #endif
                ++(*counter);
            }
        }
        const bool trySong=op==0 && !count && urls.size()==1
            && urls[0].getLocalFile().hasFileExtension("mid;midi");
        MessageManager::callAsync([weak,worker,item,op,failed,count,failure,refresh,trySong,urls]{
            if(!weak)return;
            auto& s=*weak.getComponent();s.busy=false;s.library=*worker;s.batchSize=0;
            if(trySong){s.loadSong(urls[0],s.songBank.font?s.songBank:s.font);return;}
            if(count){
                if(s.songBank.font){
                    auto updated=s.library.find(s.songBank.id);
                    if(updated.file!=s.songBank.file){
                        s.clearFingers();s.saveTrackMix();s.songBank=updated;s.sequence.reset();s.trackRows.clear();s.songFile=File();
                        s.player.controlSong(Player::Clear);s.later();
                    }
                }
                if(op==2){s.fav.removeString(item.id);s.later();}
                s.showLibrary(item.font);s.selected=op==2?String():item.id;
                if(refresh)s.load(s.library.find(s.style.id),s.library.find(s.font.id),s.bpm);
                s.toast(op==2?"已移除"_u:op==1?"已恢复上一版"_u:("已导入 "_u+String(count)+" 项"_u+(failed?"，跳过 "_u+String(failed)+" 项"_u:String())));
            }else s.toast(failure.isNotEmpty()?failure:"没有找到可导入的音源或风格"_u,4000);
            s.repaint();
        });
    });
}
void Studio::showMenu(R r,StringArray entries,int currentIndex,std::function<void(int)> handle,int first){
    PopupMenu m;
    for(int i=0;i<entries.size();++i)
        m.addItem(i+1,entries[i],true,i+first==currentIndex);
    m.showMenuAsync(PopupMenu::Options().withTargetComponent(this).withTargetScreenArea(localAreaToGlobal(r))
        .withStandardItemHeight(34).withMaximumNumColumns(1).withItemThatMustBeVisible(jmax(1,currentIndex+1-first)),
        [weak=SafePointer<Studio>(this),handle,first](int i){if(i>0 && weak){handle(i-1+first);weak->later();weak->repaint();}});
}
void Studio::edit(R r,int idx,int field){
    if(!field && bank!=2){custom=pads;initPads(2);}
    auto& p=custom[idx];
    StringArray a=field==1?types:roots;
    if(field==1)a.set(0,"Maj");if(field==2)a.insert(0,"根音"_u);
    showMenu(r,a,field==0?p.root:field==1?p.type:p.bass+1,[this,r,idx,field](int n){
        auto& q=custom[idx];if(!field)q.root=n;else if(field==1)q.type=n;else q.bass=n-1;
        pads=custom;trigger(idx);
        if(field<2)edit(r,idx,field+1);
    });
}
void Studio::switchTo(int i){
    clearFingers();if(i!=3)player.learn=-1;
    if(online){++cloudSerial;cloudWait=false;online=false;cloudSearch.setVisible(false);}
    if(i==4 && page!=4)settingsReturn=page;
    player.setSongPage(i==5 || (i==4 && settingsReturn==5));voiceTrack=-1;
    outputTick=0;
    scrub=-1;scrubFinger=-1;
    if(i==5) refreshSongs();
    page=i;scroll=0;licence.reset();search.setVisible(i==1);
    if(isShowing())grabKeyboardFocus();resized();repaint();
}
void Studio::showLibrary(bool f){sounds=f;styleFilter.clear();search.clear();selected=f?font.id:style.id;switchTo(1);}
void Studio::credentials(int i){
    auto path=root.getChildFile("Legal").getChildFile(StringArray{"Notices.txt","AGPL.txt","GeneralUser-GS.txt","JUCE.txt","Privacy.md"}[i]);
    licence=std::make_unique<TextEditor>();
    addAndMakeVisible(*licence);licence->setMultiLine(true,true);licence->setReadOnly(true);
    licence->setColour(TextEditor::textColourId,ink);licence->setColour(TextEditor::backgroundColourId,white);
    licence->setText(path.loadFileAsString());licence->setCaretPosition(0);resized();
}
void Studio::resized(){
    bounds=getLocalBounds();
   #if JUCE_IOS
    if(auto* display=Desktop::getInstance().getDisplays().getDisplayForRect(getScreenBounds()))
        bounds=display->safeAreaInsets.subtractedFrom(bounds);
   #endif
    wide=bounds.getWidth()>=850 && bounds.getHeight()>=570;
    if(wide)oct=jmin(6,oct);
    portrait=bounds.getWidth()<595;shortView=!portrait && !wide;
    int gap=wide?26:12; bounds=bounds.reduced(gap,wide?12:5);
   #if JUCE_IOS
    if(routePicker){
        routePicker->setBounds(routeBounds());
        routePicker->setVisible(page==4 && !licence);
    }
   #endif
    if(online)cloudLayout();
    if(licence)licence->setBounds(bounds.withTrimmedTop(wide?116:87));
    if(page==1){
        auto r=bounds.withTrimmedTop((wide?66:45)+(wide?64:48));
        auto tools=r.removeFromTop(36);
        if(!sounds)tools.removeFromRight(wide?242:134);
        search.setBounds(tools);
    }
    repaint();
}
void Studio::timerCallback(){
    if(connection && --outputTick<=0){
        outputTick=24;
       #if JUCE_IOS
        const auto name=page==4?currentRouteName():String();
       #else
        player.checkOutput();
        const auto name=player.activeOutput();
       #endif
        if(routeName!=name || routeRate!=player.rate.load()){
            routeName=name;routeRate=player.rate.load();repaint();
        }
    }
    auto next=player.get();
    auto previousSong=playback;
    if(online && !cloudWait && cloudResize>0 && Time::getMillisecondCounterHiRes()>=cloudResize)cloudList(cloudPage);
    if(page==5)playback=player.songStatus();
    bool change=state.status.playing||next.status.playing||busy||next.status.sync_start!=state.status.sync_start
        ||state.loop.mode!=next.loop.mode || next.status.tempo!=state.status.tempo || next.status.melody_patch!=state.status.melody_patch
        || std::strcmp(next.status.chord_name,state.status.chord_name) || next.peak>.002f || state.peak>.002f;
    if(page==5 && (previousSong.playing || playback.playing || previousSong.repeat!=playback.repeat || playback.position!=previousSong.position)) change=true;
    state=next;
    if(state.status.tempo>0 && state.status.tempo!=bpm){bpm=state.status.tempo;later();}
    int learned=player.learned.exchange(-1);
    if(learned>=0){
        int idx=learned>>16,s=(learned>>8)&255,n=learned&255;
        if(idx<12){
            for(auto& b:player.settings.map)if(b.matches(s,n))b.number=-1;
            player.settings.map[idx]={s&240,n,s&15};player.apply();later();toast("已绑定  "_u+mapping[idx]);
        }
    }
    if(player.midiActivity.exchange(false)){change=true;midiLight=true;}else if(midiLight){midiLight=false;change=true;}
    auto now=Time::currentTimeMillis();
    if(now>expiry && message.isNotEmpty()){message.clear();change=true;}
    if(saveTime && now>=saveTime)save();
    if(change)repaint();
#include "../Tests/Smoke.inc"
}
void Studio::label(R r,String s,float size,Colour c,bool bold,int just){
    if(r.isEmpty()||s.isEmpty())return;
    canvas->setColour(c);canvas->setFont(Font(FontOptions(size,bold?Font::bold:Font::plain)));
    canvas->drawFittedText(s,r,just,1,.76f);
}
void Studio::line(R r,Colour c){canvas->setColour(c);canvas->fillRect(r);}
void Studio::box(R r,Colour c,float rad){canvas->setColour(c);canvas->fillRoundedRectangle(r.toFloat(),rad);}
void Studio::tap(R r,Fn fn,std::function<void(float)> drag){hits.push_back({r,fn,drag});}
void Studio::btn(R r,String s,Fn fn,int look,float size){
    Colour fill=look==1?ink:look==2?hot:look==3?mint:look==4?ghost:look==5?paper:look==6?Colour(0xff2b4540):white;
    if(isHot(r))fill=fill.interpolatedWith(look==1||look==6?white:ink,.055f);
    box(r,fill,jmin(9.f,r.getHeight()*.26f));
    label(r.reduced(3,0),s,size,look==1||look==2||look==6?white:ink,true,mid);tap(r,fn);
}
void Studio::menuBtn(R r,String s,Fn fn,int look){
    btn(r,"",fn,look);
    auto c=look==1?white:ink;label(r.reduced(10,0).withTrimmedRight(11),s,wide?16:14,c,true);
    float x=r.getRight()-15,y=r.getCentreY()-2;
    canvas->setColour(c);canvas->drawLine(x-4,y,x,y+4,1.6);canvas->drawLine(x,y+4,x+4,y,1.6);
}
void Studio::paint(Graphics& g){
    g.fillAll(paper);canvas=&g;hits.clear();keys.clear();viewport={};keyboard={};
    auto r=bounds;drawHeader(r.removeFromTop(wide?66:45));
    if(!page)drawPlay(r);
    if(page==1)drawLibrary(r);
    if(page==2)drawMix(r);
    if(page==3)drawPorts(r);
    if(page==4)drawAbout(r);
    if(page==5){if(online)drawCloud(r);else drawSong(r);}
    String msg=message;
   #if JUCE_IOS
    // A timer scheduled at construction may fire before the first UIKit frame.
    // Defer system audio and MIDI setup until the performance view is visible.
    if(!connection)msg="正在连接音频设备…"_u;
    if(afterFirstPaint && isShowing()){
        Timer::callAfterDelay(120,afterFirstPaint);
        afterFirstPaint={};
    }
   #endif
    if(busy)msg=batchSize<0?"正在更新素材…"_u:batchSize>0?"正在导入素材   "_u+String(jmin(batchSize,progress->load()))+" / "+String(batchSize):"正在载入音源与伴奏…"_u;
    if(songBusy)msg="正在载入 MIDI 歌曲与音色库…"_u;
    else if(!busy && player.error.isNotEmpty())msg="音频设备不可用 · 点此重试"_u;
    if(msg.isNotEmpty()){
        R alert=bounds.withSizeKeepingCentre(jmin(bounds.getWidth(),jmax(210,msg.length()*16+48)),40).withY(bounds.getBottom()-48);
        box(alert,ink.withAlpha(.96f),20);label(alert.reduced(12,1),msg,15,white,true,mid);
        tap(alert,[this]{if(player.error.isNotEmpty())player.start();message.clear();});
    }
    canvas=nullptr;
}
void Studio::drawHeader(R r){
    r.removeFromBottom(wide?13:5);
    auto mark=r.removeFromLeft(wide?42:31).withSizeKeepingCentre(wide?42:31,wide?42:31);
    {Graphics::ScopedSaveState save(*canvas);Path p;p.addRoundedRectangle(mark.toFloat(),wide?11:8);canvas->reduceClipRegion(p);canvas->drawImage(logo,mark.toFloat());}
    tap(mark,[this]{switchTo(4);});
    if(!portrait){
        r.removeFromLeft(10);label(r.removeFromLeft(108),"MaoJam",28,ink,true);
    }
    auto info=r.removeFromRight(wide?124:38);
    if(wide){
        canvas->setColour(midiLight?hot:player.ready()?Colour(0xff418969):dim);
        canvas->fillEllipse(float(info.getX()+4),float(r.getCentreY()-4),8,8);
       #if !JUCE_IOS
        auto audio=info.withTrimmedRight(35);
        tap(audio,[this,audio]{chooseOutput(audio);});
       #endif
        label(info.withTrimmedLeft(20),player.ready()?String(int(player.rate.load()/100)/10.,1)+" kHz":"载入中"_u,14,sub);
    }
    btn(info.removeFromRight(34).withSizeKeepingCentre(32,32),"•••"_u,[this]{switchTo(page==4?settingsReturn:4);},page==4?1:4,15);
    auto tabs=r.withSizeKeepingCentre(jmin(wide?480:365,r.getWidth()-8),wide?42:36);
    box(tabs,ghost,12);
    const int pages[]={0,5,1,2,3};
    for(int i=0;i<5;i++){
        auto t=cell(tabs.reduced(3),i,5,1);
        int target=pages[i];
        btn(t,StringArray{"演奏"_u,"歌曲"_u,"素材库"_u,"混音"_u,"MIDI"}[i],
            [this,target]{if(target==1)showLibrary(false);else switchTo(target);},target==page?1:4,wide?17:14);
    }
}
void Studio::drawDeck(R r){
    box(r,dark,wide?18:13);
    auto area=r.reduced(wide?24:10,5);
    auto left=area.removeFromLeft(int(area.getWidth()*(portrait?.39:.365)));
    auto right=area.removeFromRight(wide?235:portrait?106:165);
    int cy=area.getCentreY();
    if(wide){
        int size=jmin(78,r.getHeight()-26);
        auto disk=left.removeFromLeft(size+14).withSizeKeepingCentre(size,size).toFloat();
        canvas->setColour(Colour(0xff081917));canvas->fillEllipse(disk);
        for(int i=2;i<=size/4;i+=4){canvas->setColour(Colour(0xff28423d));canvas->drawEllipse(disk.reduced(i),.9);}
        auto centre=disk.reduced(size*.29f);
        canvas->setColour(hot);canvas->fillEllipse(centre);
        canvas->setColour(dark);canvas->fillEllipse(centre.withSizeKeepingCentre(6,6));
        float a=state.status.playing?float(fmod(state.samples/player.rate.load()*3.49,MathConstants<double>::twoPi)):1.05f;
        juce::Point<float> pos=disk.getCentre().getPointOnCircumference(size*.34f,a);
        canvas->setColour(mint);canvas->fillEllipse(pos.x-2,pos.y-2,4,4);
        left.removeFromLeft(7);
    }
    auto lr=left.withTrimmedRight(5);
    int top=wide?31:20;
    label(lr.withY(cy-top-10).withHeight(18),wide?"STYLE    /    伴奏风格"_u:"STYLE",wide?13:11,dim,true);
    label(lr.withY(cy-(wide?17:12)).withHeight(wide?34:24),style.name+"  ›"_u,wide?28:portrait?17:20,white,true);
    label(lr.withY(cy+top-8).withHeight(18),String(style.num)+" / "+String(style.den)+"    ·    "_u+(state.status.playing?"播放中"_u:state.status.sync_start?"同步待机"_u:"就绪"_u),wide?15:12,mint,true);
    tap(r.withRight(area.getX()),[this]{showLibrary(false);});
    for(int x:{area.getX(),right.getX()})line({x,cy-top,1,top*2},Colour(0xff345048));
    auto chord=state.status.chord_name[0]?nativeChord(String(state.status.chord_name)):symbol(pads[which],key);
    auto title=area.withTrimmedBottom(wide?14:10).reduced(6,0);
    label(title,chord,wide?57:portrait?30:36,white,true,mid);
    int n=jlimit(1,18,style.num);
    auto lights=area.withSizeKeepingCentre(jmin(area.getWidth()-16,n*(wide?38:19)),wide?6:4).withY(cy+(wide?28:17));
    for(int i=0;i<n;i++)box(cell(lights,i,n,wide?5:2),state.status.playing&&i+1==state.status.current_beat?hot:Colour(0xff49675c),2);
    auto b=right.withSizeKeepingCentre(right.getWidth()-(wide?22:4),wide?42:32).withCentre({right.getCentreX()+(wide?8:3),cy});
    int step=wide?42:portrait?24:32;
    btn(b.removeFromLeft(step),"−"_u,[this]{changeBpm(bpm-1);},6,wide?25:17);
    btn(b.removeFromRight(step),"+",[this]{changeBpm(bpm+1);},6,wide?25:17);
    label(b.translated(0,wide?-5:-4),String(bpm),wide?38:24,mint,true,mid);
    label(b.withY(cy+(wide?12:6)).withHeight(19),wide?"TAP  ·  BPM"_u:"BPM",wide?13:11,dim,true,mid);
    tap(b,[this]{
        auto now=Time::getMillisecondCounterHiRes(),delta=now-lastTap;lastTap=now;
        if(delta>=240 && delta<=3000)changeBpm(roundToInt(60000/delta));else toast("跟随节拍再点一次测速"_u,1200);
    });
}
void Studio::drawTransport(R r){
    auto& st=state.status;
    auto start=[this]{togglePlay();};
    auto intro=[this]{player.cmd(3+main);};
    auto sync=[this]{player.cmd(2);};
    auto brk=[this]{player.cmd(7);};
    if(!wide){
        // Align each variation with its fill, including in the landscape column.
        const int gap=6;
        auto controls=r.removeFromTop(jlimit(38,44,r.getHeight()/4));
        r.removeFromTop(gap);
        auto sections=row(r,0,2,gap);
        auto fills=row(r,1,2,gap);
        btn(cell(controls,0,4),st.playing?"停止"_u:"播放"_u,start,st.playing?1:2);
        btn(cell(controls,1,4),st.playing?"尾奏"_u:"前奏"_u,intro,st.ie_pending?3:0,15);
        btn(cell(controls,2,4),st.playing?"清和弦"_u:"同步"_u,sync,st.sync_start?3:0,15);
        btn(cell(controls,3,4),"Break",brk,0,15);
        const float size=sections.getWidth()>=355?19.f:16.f;
        for(int i=0;i<4;i++){
            const auto letter=String::charToString('A'+i);
            btn(cell(sections,i,4),"Main "+letter,[this,i]{main=i;player.cmd(SRA_CMD_MAIN_A+i);},
                main==i?1:0,size);
            btn(cell(fills,i,4),"Fill "+letter,[this,i]{main=i;player.cmd(SRA_CMD_FILL_A+i);},
                main==i&&st.fill_pending?2:4,size);
        }
        return;
    }
    auto group=r.removeFromLeft(int(r.getWidth()*.28));
    auto a=cell(group,0,3,6);
    btn(a,"",start,st.playing?1:2);
    auto ic=a.withSizeKeepingCentre(16,16).translated(wide?-21:0,0);
    if(st.playing)box(ic,white,3);else{
        Path p;p.addTriangle(ic.getX()+2,ic.getY(),ic.getX()+2,ic.getBottom(),ic.getRight(),ic.getCentreY());
        canvas->setColour(white);canvas->fillPath(p);
    }
    if(wide)label(a.withTrimmedLeft(a.getWidth()/2-4),st.playing?"停止"_u:"播放"_u,16,white,true);
    btn(cell(group,1,3),st.playing?"尾奏"_u:"前奏"_u,intro,st.ie_pending?3:0,wide?16:14);
    btn(cell(group,2,3),st.playing?"清和弦"_u:"同步"_u,sync,st.sync_start?3:0,wide?16:14);
    r.removeFromLeft(wide?17:6);
    btn(r.removeFromRight(wide?83:58),"Break",brk,0,wide?17:13);r.removeFromRight(wide?13:6);
    for(int j=0;j<2;j++){
        auto g=cell(r,j,2,wide?16:6);
        label(g.removeFromLeft(wide?47:33),j?"FILL":"MAIN",wide?14:11,sub,true,mid);
        for(int i=0;i<4;i++)btn(cell(g,i,4,wide?5:3),String::charToString('A'+i),[this,i,j]{main=i;player.cmd((j?8:12)+i);},main==i&&(!j||st.fill_pending)?(j?2:1):0,wide?18:15);
    }
}
void Studio::drawPads(R r){
    int gap=wide?9:6;
    auto t=r.removeFromTop(wide?38:33);
    if(wide)label(t.removeFromLeft(112),"和弦垫"_u,21,ink,true);
    auto group=t.removeFromLeft(jmin(wide?235:161,int(t.getWidth()*.45)));
    for(int j=0;j<3;j++)btn(cell(group,j,3,3),presets[j],[this,j]{initPads(j);trigger(which);},bank==j?1:4,wide?15:13);
    t.removeFromLeft(6);
    auto editBtn=t.removeFromRight(wide?78:44);
    btn(editBtn,"编辑"_u,[this,editBtn]{
        if(bank==2)edit(editBtn,which,0);
        else confirm("复制到自定义？"_u,"复制当前 20 个和弦，替换自定义面板，然后依次选择根音、和弦类型和低音。"_u,[this,editBtn]{edit(editBtn,which,0);});
    },4,wide?15:13);
    t.removeFromRight(5);
    btn(t.removeFromRight(wide?66:40),numbers?"音名"_u:"级数"_u,[this]{numbers=!numbers;later();},numbers?3:4,wide?15:13);
    t.removeFromRight(5);
    if(wide){
        btn(t.removeFromRight(34),"+",[this]{changeKey(key+1);},0,21);
        auto k=t.removeFromRight(59);
        btn(k,roots[key]+" 调"_u,[this,k]{showMenu(k,roots,key,[this](int n){changeKey(n);});},0,16);
        btn(t.removeFromRight(34),"−"_u,[this]{changeKey(key-1);},0,21);
    }else menuBtn(t,roots[key]+" 调"_u,[this,t]{showMenu(t,roots,key,[this](int n){changeKey(n);});});
    r.removeFromTop(wide?13:7);
    int cols=shortView?5:4;
    for(int i=0;i<20;i++){
        auto a=cell(row(r,i/cols,20/cols,gap),i%cols,cols,gap);
        bool selectedPad=which==i;
        if(state.status.playing && state.status.chord_name[0]){
            auto n=nativeChord(String(state.status.chord_name)).replace("b","♭"_u).replace("#","♯"_u);
            auto target=symbol(pads[i],key);
            selectedPad=n==target && (which==i || target!=symbol(pads[which],key));
        }
        auto fill=selectedPad?hot:isHot(a)?Colour(0xffffeadc):white;
        int depth=selectedPad?1:3;
        box(a,selectedPad?Colour(0xffb64021):Colour(0xffd2d3c9),wide?12:9);
        auto face=a.withTrimmedBottom(depth);
        box(face,fill,wide?12:9);
        auto text=symbol(pads[i],key,numbers);
        auto col=selectedPad?white:ink;
        bool roomy=face.getHeight()>=49 && wide;
        if(roomy){
            label(face.reduced(12,5).withHeight(14),String::charToString(shortcuts[i]).toUpperCase(),12,selectedPad?white:sub,true);
            label(face.reduced(12,5).withHeight(14),numbers?roots[(pads[i].root+key)%12]:deg[pads[i].root],13,selectedPad?white:sub,true,end);
        }
        label(face.reduced(5,0).translated(0,roomy?5:0),text,wide?jmin(32.f,face.getHeight()*.49f):jmin(face.getWidth()<80?16.f:21.f,face.getHeight()*.55f),col,true,mid);
        tap(a,[this,i]{trigger(i);});
    }
}
void Studio::drawLoop(R r){
    auto info=state.loop;
    auto lengthMenu=[this,r]{
        StringArray options{"手动结束"_u};for(int i=1;i<=64;i++)options.add(String(i)+" 小节"_u);
        showMenu(r,options,bars<0?0:bars,[this](int i){if(state.loop.mode==0)bars=i?i:-1;else toast("先关闭当前循环"_u);});
    };
    auto caption=StringArray{"录制循环"_u,"取消等待"_u,"结束录制"_u,"关闭循环"_u}[info.mode];
    if(info.mode==2 && bars>0)caption="取消录制"_u;
    if(!wide){
        box(r,ghost,10);
        auto a=r.reduced(3);
        menuBtn(a.removeFromLeft(jmin(104,a.getWidth()/3)),bars<0?"手动"_u:String(bars)+" 小节"_u,lengthMenu,4);
        btn(a.removeFromRight(96),caption,[this]{recording();},info.mode==2?2:1,14);
        label(a,info.mode?StringArray{"","等待和弦"_u,"录制 · "_u+String(info.bar),"循环 · "_u+String(info.bar)}[info.mode]:"LOOP",14,sub,true,mid);
        if(info.mode)box(a.withHeight(3).withY(a.getBottom()-4).withWidth(int(a.getWidth()*info.progress)),hot,1);
        return;
    }
    box(r,Colour(0xffe3e6dc),15);r.reduce(16,14);
    auto top=r.removeFromTop(32);
    label(top,"和弦循环"_u,19,ink,true);
    label(top,"LOOP",13,sub,true,end);
    auto action=r.removeFromBottom(jmin(42,r.getHeight()/4));
    btn(action,caption,[this]{recording();},info.mode==2?2:1,16);
    r.removeFromBottom(10);
    auto choose=r.removeFromBottom(jmin(34,r.getHeight()/4));
    for(int i=0;i<5;i++){
        int k=i<4?1<<i:-1;
        btn(cell(choose,i,5,4),k<0?"手动"_u:String(k),[this,k]{if(!state.loop.mode){bars=k;later();}},bars==k?1:0,14);
    }
    auto foot=r.removeFromBottom(34);
    label(foot,"录制长度"_u,14,sub,true);
    label(foot,bars==-1?"手动  ›"_u:String(bars)+" 小节  ›"_u,15,ink,true,end);tap(foot,lengthMenu);
    auto circle=r.reduced(0,7);
    int d=jmin(circle.getWidth()-14,circle.getHeight());
    if(d<42)return;
    auto ring=circle.withSizeKeepingCentre(d,d);
    auto centre=ring.getCentre().toFloat();float radius=d*.46f;
    for(int k=0;k<60;k++){
        float a=MathConstants<float>::twoPi*k/60;
        auto a1=centre.getPointOnCircumference(radius,a),a2=centre.getPointOnCircumference(radius-(k%5==0?10.f:5.f),a);
        canvas->setColour((info.mode&&k<=info.progress*60)||(!info.mode&&!k)?hot:k%5?Colour(0xffacb9ad):sub);
        canvas->drawLine({a1,a2},k%5?1.5f:2.3f);
    }
    label(ring.reduced(13,0).translated(0,d>96?-8:0),info.mode?String(info.bar):bars<0?"∞"_u:String(bars),jmin(44.f,d*.33f),ink,true,mid);
    if(d>96)label(ring.translated(0,d/6),StringArray{"小节"_u,"等待和弦"_u,"录制中"_u,"回放中"_u}[info.mode],14,sub,true,mid);
}
void Studio::drawKeyboard(R r){
    auto t=r.removeFromTop(wide?34:32);
    int octW=wide?40:31;
    btn(t.removeFromLeft(octW),"−"_u,[this]{clearFingers();oct=jmax(1,oct-1);later();},4,18);
    label(t.removeFromLeft(wide?52:37),"C"+String(oct),15,ink,true,mid);
    btn(t.removeFromLeft(octW),"+",[this]{clearFingers();oct=jmin(wide?6:7,oct+1);later();},4,18);
    t.removeFromLeft(7);
    auto patch=t.removeFromLeft(jmin(202,t.getWidth()));
    menuBtn(patch,program(player.settings.patch),[this,patch]{
        StringArray opts;for(int i=0;i<128;i++)opts.add(String(i+1)+"   "+program(i));
        showMenu(patch,opts,player.settings.patch,[this](int p){player.settings.patch=p;player.apply();later();});
    });
    if(wide){
        btn(t.removeFromRight(80),"急停"_u,[this]{player.panic();clearFingers();},4);
        t.removeFromRight(17);
        level(t.removeFromRight(jmin(305,t.getWidth()-3)),0,"总音量"_u,true);
    }
    r.removeFromTop(7);keyboard=r;
    int n=wide?22:portrait?8:15;
    const int semis[]={0,2,4,5,7,9,11};box(r,ink,7);
    for(int pass=0;pass<2;++pass)for(int i=0;i<n;i++){
        int base=(oct+1)*12+12*(i/7)+semis[i%7];int k=base+pass;
        if(pass && (i%7==2||i%7==6||i==n-1))continue;
        auto a=cell(r.reduced(1),i,n,1);
        if(pass)a={a.getRight()-a.getWidth()*3/10,r.getY(),a.getWidth()*6/10,r.getHeight()*61/100};
        bool down=std::any_of(fingers.begin(),fingers.end(),[k](auto x){return x.second==k;});
        box(a,down?hot:pass?ink:white,pass?3:4);
        if(!pass && i%7==0)label(a.withTop(a.getBottom()-19),"C"+String(k/12-1),12,sub,true,mid);
        if(k<=127)keys.push_back({a,k});
    }
}
void Studio::drawPlay(R r){
    int gap=wide?14:7;
    drawDeck(r.removeFromTop(wide?jlimit(92,118,r.getHeight()/6):portrait?78:60));
    r.removeFromTop(gap);
    if(wide){
        drawTransport(r.removeFromTop(44));r.removeFromTop(gap);
        auto k=r.removeFromBottom(jlimit(107,151,r.getHeight()/4));
        drawKeyboard(k);r.removeFromBottom(gap);
        auto loop=r.removeFromRight(jlimit(224,274,r.getWidth()/4));r.removeFromRight(19);
        drawLoop(loop);drawPads(r);
    }else{
        // Keep all twenty pads visible. Only spend extra height on large phones.
        R controls;
        if(portrait){
            const int transportHeight=jlimit(138,188, r.getHeight()*2/7);
            controls=r.removeFromTop(transportHeight);
            r.removeFromTop(gap);
        }else{
            controls=r.removeFromLeft(jlimit(270,346,r.getWidth()*42/100));
            r.removeFromLeft(10);
        }
        auto& footerParent=portrait?r:controls;
        auto bottom=footerParent.removeFromBottom(38);
        footerParent.removeFromBottom(gap);
        drawTransport(controls);
        btn(bottom.removeFromRight(67),showKeys?"和弦垫"_u:"键盘"_u,[this]{showKeys=!showKeys;clearFingers();},4,14);
        bottom.removeFromRight(5);drawLoop(bottom);
        if(showKeys)drawKeyboard(r);else drawPads(r);
    }
}
void Studio::drawLibrary(R r){
    auto t=r.removeFromTop(wide?64:48).reduced(0,wide?11:5);
    btn(t.removeFromLeft(wide?120:70),"伴奏风格"_u,[this]{showLibrary(false);},sounds?4:1,wide?17:14);
    t.removeFromLeft(4);btn(t.removeFromLeft(wide?102:59),"音源"_u,[this]{showLibrary(true);},sounds?1:4,wide?17:14);
    btn(t.removeFromRight(wide?128:86),"+ 导入"_u,[this]{pick();},2,wide?17:15);
   #if !JUCE_IOS
    t.removeFromRight(7);btn(t.removeFromRight(122),"导入文件夹"_u,[this]{pick(true);},4);
   #endif
    auto tools=r.removeFromTop(43).withHeight(36);
    if(!sounds){
        auto filter=tools.removeFromRight(wide?234:128);
        menuBtn(filter,styleFilter.isEmpty()?"全部风格"_u:styleFilter,[this,filter]{
            StringArray opts={"全部风格"_u,"MaoJam","GM","Genos2","已导入"_u};
            for(const auto& e:library.items)
                if(e.bank.isNotEmpty())opts.addIfNotAlreadyThere(e.bank+" · "_u+e.category);
            showMenu(filter,opts,jmax(0,opts.indexOf(styleFilter)),[this,opts](int index){
                styleFilter=index?opts[index]:String();
                scroll=0;selected.clear();repaint();
            });
        },styleFilter.isEmpty()?0:1);
    }
    auto item=library.find(selected);
    auto foot=r.removeFromBottom(wide?92:78);
    auto acts=foot.removeFromBottom(wide?44:39);
    auto chosen=sounds?font.id:style.id;
    bool active=chosen==item.id;
    const auto query=search.getText().trim();
    std::vector<const Item*> pinned, plain;
    for(const auto& e:library.items){
        if(e.font!=sounds)continue;
        if(styleFilter.isNotEmpty()){
            const auto source=!e.builtIn?"已导入"_u:e.bank.isEmpty()?"MaoJam":e.bank;
            if(styleFilter!=source && styleFilter!=source+" · "_u+e.category)continue;
        }
        if(query.isNotEmpty() && !e.name.containsIgnoreCase(query) && !e.tags.containsIgnoreCase(query))continue;
        (fav.contains(e.id)?pinned:plain).push_back(&e);
    }
    pinned.insert(pinned.end(),plain.begin(),plain.end());
    label(foot,sounds?"SF2 / SF3   ·   同名导入可更新，保留上一版"_u:
        String(int(pinned.size()))+" 个风格    ·    "_u+(styleFilter.isEmpty()?"全部风格"_u:styleFilter),wide?15:13,sub);
    if(!item.id.isEmpty()){
        auto useBox=acts.removeFromRight(wide?173:108);
        btn(useBox,active?"使用中"_u:"载入演奏"_u,[this,item,active]{if(!active)use(item);else switchTo(0);},active?1:2,wide?17:15);
        if(!item.builtIn){
            if(!active)btn(acts.removeFromLeft(wide?90:60),"移除"_u,[this,item]{
                confirm("移除 "_u+item.name+"？"_u,"将同时删除此素材的历史版本。外部原文件保持不变。"_u,[this,item]{processFiles({},2,item.id);});
            },4,15);
            acts.removeFromLeft(6);
            if(library.canRollback(item.id))btn(acts.removeFromLeft(wide?142:102),"恢复上一版"_u,[this,item]{
                confirm("切回上一版？"_u,"当前版本仍会保留。已载入的素材将停止播放并重新加载。"_u,[this,item]{processFiles({},1,item.id);});
            },0,15);
        }else label(acts,"内置素材"_u,15,sub,true);
    }
    viewport=r;
    Graphics::ScopedSaveState sc(*canvas);canvas->reduceClipRegion(r);
    int h=wide?61:54,y=r.getY()-int(scroll);int count=0;
    for(const auto* entry:pinned){
        const auto& e=*entry;
        R a(r.getX(),y,r.getWidth()-6,h-5);y+=h;++count;
        auto clip=a.getIntersection(r);if(clip.isEmpty())continue;
        const bool liked=fav.contains(e.id);
        box(a,e.id==selected?ink:white);
        auto c=e.id==selected?white:ink;
        auto b=a;
        auto star=b.removeFromLeft(wide?55:39);
        label(star,liked?"★"_u:"☆"_u,24,liked?hot:dim,false,mid);tap(star.getIntersection(r),[this,id=e.id]{if(fav.contains(id))fav.removeString(id);else fav.add(id);later();});
        if(wide)label(b.removeFromRight(210),e.bank.isNotEmpty()?e.bank+" · "_u+e.category:e.builtIn?"MaoJam":"已导入"_u,15,c.withAlpha(.8f),false,mid);
        auto meta=b.removeFromRight(wide?163:100);
        label(meta,e.font?File::descriptionOfSizeInBytes(e.file.getSize()):String(e.bpm)+" BPM   "+String(e.num)+"/"+String(e.den),wide?16:13,c,true,mid);
        if(e.id==chosen)label(b.removeFromRight(26),"✓"_u,19,hot,true,mid);
        if(!wide && e.bank.isNotEmpty())
            label(b.removeFromBottom(18),e.bank+" · "_u+e.category,12,c.withAlpha(.74f));
        label(b,e.name,wide?19:16,c,true);
        tap(clip.withTrimmedLeft(star.getWidth()),[this,e]{if(e.id==selected)use(e);else selected=e.id;repaint();});
    }
    scrollMax=jmax(0,count*h-r.getHeight())*1.f;
    if(scroll>scrollMax){scroll=scrollMax;repaint();}
    if(!count)label(r,"未找到匹配的素材"_u,17,sub,true,mid);
    if(scrollMax>0)box({r.getRight()-4,r.getY()+int((r.getHeight()-32)*scroll/scrollMax),4,32},sub,2);
}
void Studio::level(R r,int part,String name,bool compact){
    auto& s=player.settings;
    float value=part<5?s.level[part]:part==5?s.verb:s.chorus;
    auto update=[this,part](float v){
        auto& a=player.settings;
        if(part<5)a.level[part]=v;else if(part==5)a.verb=v;else a.chorus=v;
        player.apply();later();repaint();
    };
    auto lab=r.removeFromLeft(compact?66:wide?100:70);
    label(lab,name,compact?15:wide?19:16,value>0?ink:sub,true);tap(lab,[update,value]{update(value>0?0:.8f);});
    label(r.removeFromRight(54),String(roundToInt(value*100))+"%",compact?14:16,sub,true,end);
    auto track=r.reduced(10,0).withSizeKeepingCentre(r.getWidth()-20,compact?5:7);
    box(track,Colour(0xffced4c9),4);int w=int(value*track.getWidth());
    if(w)box(track.withWidth(w),part==0?hot:ink,4);
    int rad=compact?8:10;canvas->setColour(ink);canvas->fillEllipse(float(track.getX()+w-rad),float(track.getCentreY()-rad),rad*2.f,rad*2.f);
    tap(r,[]{},[update,track](float x){update(jlimit(0.f,1.f,(x-track.getX())/track.getWidth()));});
}
void Studio::drawMix(R r){
    auto t=r.removeFromTop(wide?62:45);
    label(t.removeFromLeft(portrait?72:135),"混音台"_u,wide?23:18,ink,true);
    auto tone=t.removeFromRight(wide?290:portrait?138:165).reduced(0,wide?11:4);
    menuBtn(tone,font.name,[this]{showLibrary(true);});
    t.removeFromRight(8);
    btn(t.removeFromRight(wide?120:66).reduced(0,wide?11:4),state.status.playing?"停止"_u:"播放"_u,[this]{togglePlay();},2);
    auto footer=r.removeFromBottom(shortView?39:wide?128:118);
    if(!shortView){
        auto sceneHead=footer.removeFromTop(36);
        label(sceneHead,"场景记忆"_u,17,ink,true);
        label(sceneHead.withTrimmedLeft(80),"保存风格、和弦、音色与混音"_u,14,sub,false,end);
    }
    for(int i=0;i<4;i++){
        auto area=cell(footer,i,4);
        if(shortView){
            btn(area,"场景 "_u+String(i+1),[this,i,area]{showMenu(area,{"调用"_u,"保存"_u},-1,[this,i](int x){scene(x==1,i+1);});},4,14);
        }else{
            btn(row(area,0,2),"场景 "_u+String(i+1),[this,i]{scene(false,i+1);},1);
            btn(row(area,1,2),"保存"_u,[this,i]{scene(true,i+1);},4,15);
        }
    }
    r.removeFromBottom(8);
    box(r,white,15);r.reduce(wide?25:12,shortView?0:8);
    for(int i=0;i<7;i++){
        auto a=shortView?row(cell(r,i/4,2,22),i%4,4,1):row(r,i,7,2);
        level(a,i,StringArray{"总音量"_u,"鼓组"_u,"贝斯"_u,"伴奏"_u,"主奏"_u,"混响"_u,"合唱"_u}[i],shortView);
        if(i<6 && !shortView)line(a.withTop(a.getBottom()-1),paper);
    }
    if(shortView)btn(row(cell(r,1,2,22),3,4,1),"全部静音 / 急停"_u,[this]{player.panic();},4,13);
}
void Studio::drawPorts(R r){
    auto& s=player.settings;
    auto t=r.removeFromTop(wide?50:36);
    label(t,"MIDI",wide?23:19,ink,true);
    btn(t.removeFromRight(wide?134:81).reduced(1,2),"急停"_u,[this]{player.panic();},2,15);
    t.removeFromLeft(60);
    label(t,player.portError.isNotEmpty()?player.portError:midiLight?"收到信号"_u:"设备与控制"_u,15,sub);
    auto ports=shortView?r.removeFromLeft(237):r.removeFromTop(wide?80:141);
    for(int i=0;i<4;i++){
        auto a=wide?cell(ports,i,4,12):row(ports,i,4,3);
        label(wide?a.removeFromTop(29):a.removeFromLeft(77),StringArray{"键盘输入"_u,"控制输入"_u,"伴奏输出"_u,"分区点"_u}[i],wide?15:14,sub,true);
        if(wide)a.removeFromBottom(9);
        if(i==3){
            menuBtn(a,s.split?MidiMessage::getMidiNoteName(s.split,true,true,4)+"  ·  "_u+String(s.split):"全键主奏"_u,[this,a]{
                StringArray names{"全键主奏"_u};for(int j=1;j<=108;j++)names.add(MidiMessage::getMidiNoteName(j,true,true,4)+"  ·  "_u+String(j));
                showMenu(a,names,player.settings.split,[this](int n){player.settings.split=n;player.apply();});
            });continue;
        }
        auto devices=i==2?MidiOutput::getAvailableDevices():MidiInput::getAvailableDevices();
        StringArray names{i==1?"与键盘共用"_u:"关闭"_u},ids{""};
        auto id=i==0?s.input:i==1?s.control:s.output;
        for(auto& d:devices){names.add(d.name);ids.add(d.identifier);}
        int selectedDevice=ids.indexOf(id);
        menuBtn(a,selectedDevice<0?"未连接"_u:names[selectedDevice],[this,i,a,names,ids,selectedDevice]{
            showMenu(a,names,selectedDevice,[this,i,ids](int k){
                auto& st=player.settings;(i==0?st.input:i==1?st.control:st.output)=ids[k];player.selectPorts();
            });
        });
    }
    if(shortView)r.removeFromLeft(15);
    auto hint=r.removeFromTop(shortView?32:wide?56:46);
    btn(hint.removeFromRight(wide?137:86).reduced(0,shortView?1:5),"恢复默认"_u,[this]{player.settings.map=Settings().map;player.learn=-1;player.apply();later();},4,14);
    label(hint,player.learn>=0?"请按控制器上的按键…"_u:"点选功能后按 MIDI 键学习"_u,wide?18:14,ink,true);
    int cols=wide?3:shortView?3:2;
    for(int i=0;i<12;i++){
        auto a=cell(row(r,i/cols,12/cols,shortView?4:7),i%cols,cols);
        auto b=s.map[i];bool active=player.learn==i;
        box(a,active?ink:white,9);auto f=a.reduced(10,2);
        label(f.removeFromRight(20),"×"_u,18,active?white:sub,true,end);
        String value=b.number<0?"未绑定"_u:String(b.kind==144?"N ":"CC ")+String(b.number)+(b.channel<0?String():"  ·  Ch"_u+String(b.channel+1));
        if(f.getHeight()>=45){label(f.removeFromTop(f.getHeight()/2),mapping[i],wide?18:15,active?white:ink,true);label(f,value,14,active?mint:sub);}
        else{label(f.removeFromLeft(f.getWidth()/2),mapping[i],13,active?white:ink,true);label(f,value,12,active?mint:sub);}
        tap(a.withTrimmedRight(30),[this,i,active]{player.learn=active?-1:i;repaint();});
        tap(a.removeFromRight(30),[this,i]{player.learn=-1;player.settings.map[i].number=-1;player.apply();later();});
    }
}
#if JUCE_IOS
R Studio::routeBounds() const {
    auto r=bounds.withTrimmedTop((wide?66:45)+(wide?54:40)).withHeight(wide?106:shortView?62:86);
    return r.removeFromRight(wide?90:64).withSizeKeepingCentre(wide?56:46,wide?56:46);
}
#else
static String channelLabel(int pair){
    return String(2*pair+1)+" / "+String(2*pair+2);
}
void Studio::chooseOutput(R button){
    auto names=player.outputNames(true);
    const auto system=player.systemOutput();
    auto labels=names;
    labels.insert(0,system.isEmpty()?"跟随系统"_u:"跟随系统  ·  "_u+system);
    const auto& chosen=player.settings.audioOutput;
    int selected=chosen.isEmpty()?0:names.indexOf(chosen)+1;
    if(chosen.isNotEmpty() && !selected)selected=-1;
    showMenu(button,labels,selected,[this,names](int i){
        String name=i?names[i-1]:String();
        const auto target=i?name:player.systemOutput();
        const int pair=target==player.settings.pairDevice?player.settings.outputPair:0;
        if(player.selectOutput(name,pair))toast("当前输出  ·  "_u+player.activeOutput());
        else toast("切换失败，请检查声卡连接或占用情况"_u);
    });
}
void Studio::choosePair(R button){
    const auto active=player.activeOutput();
    StringArray pairs;
    for(int i=0;i<player.outputChannels()/2;++i)pairs.add(channelLabel(i));
    if(pairs.size()<2)return;
    showMenu(button,pairs,player.activePair(),[this,active](int i){
        const auto target=player.settings.audioOutput.isEmpty()?player.systemOutput():player.settings.audioOutput;
        if(active!=player.activeOutput() || target!=active || !player.selectOutput(player.settings.audioOutput,i))
            toast("输出已变化，请重新选择通道"_u);
    });
}
#endif
void Studio::drawOutput(R r){
    r.removeFromTop(3);r.removeFromBottom(3);
    box(r,white,12);
    auto a=r.reduced(wide?18:12,wide?12:6);
    auto hz=String(player.rate.load()/1000.,1)+" kHz";
   #if JUCE_IOS
    auto control=routeBounds();
    box(control,mint,10);
    a=a.withRight(control.getX()-10);
    auto title=a.removeFromTop(wide?28:shortView?17:23);
    label(title,"输出声卡"_u,wide?17:14,sub,true);
    if(routeName.isNotEmpty())label(title,hz,wide?15:12,sub,false,end);
    label(a,routeName.isEmpty()?"系统音频输出"_u:routeName,wide?22:16,ink,true);
   #else
    const auto active=player.activeOutput();
    const auto& chosen=player.settings.audioOutput;
    const bool fallback=chosen.isNotEmpty() && active!=chosen;
    auto controls=a.removeFromTop(wide?44:32);
    label(controls.removeFromLeft(wide?100:72),"输出声卡"_u,wide?19:15,ink,true);
    btn(controls.removeFromRight(wide?84:64),"刷新"_u,[this]{
        player.outputNames(true);player.checkOutput(true);repaint();
    },4,wide?16:14);
    controls.removeFromRight(10);
    if(player.outputChannels()>=4 && !fallback){
        auto channels=controls.removeFromRight(wide?200:152);
        label(channels.removeFromLeft(wide?83:48),wide?"输出通道"_u:"通道"_u,wide?16:14,sub,true);
        menuBtn(channels,channelLabel(player.activePair()),[this,channels]{choosePair(channels);},4);
        controls.removeFromRight(wide?24:12);
    }
    menuBtn(controls,chosen.isEmpty()?"跟随系统"_u:chosen,[this,controls]{chooseOutput(controls);},4);
    const auto status=active.isEmpty()?"没有可用的输出设备"_u:
        (fallback?"首选声卡不可用，当前输出  ·  "_u:"当前输出  ·  "_u)+active+"    "+hz;
    label(a.withTrimmedTop(wide?5:0),status,wide?16:13,fallback || active.isEmpty()?hot:sub);
   #endif
}
void Studio::drawAbout(R r){
    auto head=r.removeFromTop(wide?54:40);
    label(head.withTrimmedRight(88),licence?"关于 MaoJam"_u:"设置与帮助"_u,wide?25:19,ink,true);
    btn(head.removeFromRight(83).reduced(0,3),licence?"返回"_u:"完成"_u,[this]{if(licence){licence.reset();resized();}else switchTo(settingsReturn);},1,15);
    if(licence)return;
    drawOutput(r.removeFromTop(wide?106:shortView?62:86));
    auto legal=r.removeFromBottom(shortView?66:wide?88:90);
    StringArray names{"组件与许可"_u,"AGPL v3","音源授权"_u,"JUCE","隐私政策"_u};
    for(int i=0;i<5;i++){
        auto a=wide?cell(legal.withSizeKeepingCentre(legal.getWidth(),46),i,5):cell(row(legal,i/3,2),i%3,3);
        btn(a,names[i],[this,i]{credentials(i);},4,wide?16:14);
    }
    auto help=StringArray{"快速演奏"_u,"点击和弦，再按播放。同步待机时按和弦即可起奏。"_u,"点击速度数字可跟拍测速，按 + / − 微调。"_u,"Main 选择段落，Fill 加花后进入对应段落。"_u,"录制循环前选小节数。手动模式可再次按键收尾。"_u,"键盘分区点以下识别和弦，其余音符用于主奏。"_u,"混音页可保存 4 组场景。点击声部名称可静音。"_u,"素材库支持多选导入。同名文件保留上一版。"_u,"内置风格与音源离线可用。导入前请确认使用授权。"_u};
   #if !JUCE_IOS
    help.add("空格播放或停止，Esc 急停，数字和字母键演奏和弦。"_u);
   #endif
    r.reduce(0,shortView?3:8);
    const int cols=shortView?2:1, rows=(help.size()-1+cols-1)/cols;
    auto title=r.removeFromTop(wide?40:shortView?20:30);
    label(title,help[0],wide?21:16,ink,true);
    label(title,"MaoJam  "+String(MAOJAM_VERSION),wide?15:12,sub,false,end);
    const int h=jmin(49,r.getHeight()/rows);
    for(int i=1;i<help.size();i++){
        auto a=cell(r,(i-1)/rows,cols,12);
        label(a.withY(a.getY()+h*((i-1)%rows)).withHeight(h),help[i],wide?17:shortView?13:15,sub);
    }
}
int Studio::noteAt(juce::Point<int> p){
    for(auto it=keys.rbegin();it!=keys.rend();++it)if(it->first.contains(p))return it->second;
    return -1;
}
void Studio::clearFingers(){
    scrub=-1;scrubFinger=-1;
    for(auto kv:fingers)if(kv.second>=0)player.note(kv.second,0);
    fingers.clear();touches.clear();listFinger=-1;
}
void Studio::mouseDown(const MouseEvent& e){
    if(!e.eventComponent)return;
    if(search.hasKeyboardFocus(false) || cloudSearch.hasKeyboardFocus(false))grabKeyboardFocus();
    int id=e.source.getIndex();
    if(int k=noteAt(e.getPosition());k>=0){
        fingers[id]=k;player.note(k,jlimit(60,122,64+60*(e.y-keyboard.getY())/jmax(1,keyboard.getHeight())));repaint();return;
    }
    if(page==1 && viewport.contains(e.getPosition())){
        listFinger=id;viewDownY=e.y;startScroll=scroll;return;
    }
    for(auto it=hits.rbegin();it!=hits.rend();++it)if(it->r.contains(e.getPosition())){
        auto action=*it;
        if(action.drag){if(page==5 && scrubFinger<0 && action.r==songTrack)scrubFinger=id;touches[id]=action;action.drag(float(e.x));}else action.click();
        repaint();return;
    }
}
void Studio::mouseDrag(const MouseEvent& e){
    int id=e.source.getIndex();
    if(id==listFinger){scroll=jlimit(0.f,scrollMax,startScroll+viewDownY-e.y);repaint();return;}
    if(auto it=touches.find(id);it!=touches.end()){it->second.drag(float(e.x));return;}
    if(auto it=fingers.find(id);it!=fingers.end()){
        int k=noteAt(e.getPosition());if(k!=it->second){
            if(it->second>=0)player.note(it->second,0);
            it->second=k;if(k>=0)player.note(k,96);repaint();
        }
    }
}
void Studio::mouseUp(const MouseEvent& e){
    int id=e.source.getIndex();
    if(listFinger==id){
        listFinger=-1;
        if(e.getDistanceFromDragStart()<6 && viewport.contains(e.getPosition())){
            for(auto it=hits.rbegin();it!=hits.rend();++it)if(it->r.contains(e.getPosition())){
                auto f=it->click;f();break;
            }
        }
    }
    if(scrubFinger==id) {
        if(scrub>=0)player.controlSong(Player::Seek,scrub);
        scrub=-1;scrubFinger=-1;
    }
    touches.erase(id);
    if(auto it=fingers.find(id);it!=fingers.end()){
        int k=it->second;fingers.erase(it);
        if(k>=0 && std::none_of(fingers.begin(),fingers.end(),[k](auto kv){return kv.second==k;}))player.note(k,0);
    }
    repaint();
}
void Studio::mouseMove(const MouseEvent& e){mouseX=e.x;mouseY=e.y;repaint();}
void Studio::mouseExit(const MouseEvent&){mouseX=mouseY=-1;repaint();}
void Studio::mouseWheelMove(const MouseEvent& e,const MouseWheelDetails& d){
    if(page==1&&viewport.contains(e.getPosition())){scroll=jlimit(0.f,scrollMax,scroll-d.deltaY*270);repaint();}
}
bool Studio::keyPressed(const KeyPress& e){
    if(search.hasKeyboardFocus(false)||cloudSearch.hasKeyboardFocus(false)||licence)return false;
    if(online && e==KeyPress::escapeKey){cloudOpen(false);return true;}
    if(e==KeyPress::escapeKey && page==5 && voiceTrack>=0){voiceTrack=-1;repaint();return true;}
    if(e==KeyPress::escapeKey){player.panic();player.learn=-1;clearFingers();repaint();return true;}
    if(e.getModifiers().isCommandDown())return false;
    if(e==KeyPress::spaceKey){
        if(page==5 || (page==4 && settingsReturn==5))player.controlSong(Player::Toggle);else togglePlay();
        repaint();return true;
    }
    if(page!=0)return false;
    auto idx=String(shortcuts).indexOfChar(CharacterFunctions::toLowerCase(e.getTextCharacter()));
    if(idx>=0 && idx<20){trigger(idx);return true;}
    if(e.getTextCharacter()=='-' || e.getTextCharacter()=='+'){changeBpm(bpm+(e.getTextCharacter()=='-'?-1:1));return true;}
    return false;
}
}
