// SPDX-License-Identifier: AGPL-3.0-only
// Included by Studio.cpp. Song playback and arranger settings are independent.
bool Studio::loadVoice(Engine& engine,const Item& sound){
    if(sound.builtIn){
        MemoryMappedFile mapped(sound.file,MemoryMappedFile::readOnly);
        return mapped.getData() && engine.loadFont(mapped.getData(),mapped.getSize(),sound.id.toStdString());
    }
    MemoryBlock bytes;
    return sound.file.getSize()<=96*1024*1024 && sound.file.loadFileAsData(bytes)
        && engine.loadFont(bytes.getData(),bytes.getSize());
}
// Track / instrument names in older MIDI files often lack an encoding tag.
static String midiText(const std::string& bytes) {
    if(bytes.empty())return {};
    auto text=bytes.c_str();
    const int length=int(bytes.size());
    if(CharPointer_UTF8::isValidString(text,length))
        return String::fromUTF8(text,length).removeCharacters("\xef\xbb\xbf"_u).trim();
   #if JUCE_MAC || JUCE_IOS
    auto value=CFStringCreateWithBytes(nullptr,reinterpret_cast<const UInt8*>(text),
                                       length,kCFStringEncodingGB_18030_2000,false);
    if(value) {
        auto decoded=String::fromCFString(value);
        CFRelease(value);
        return decoded.trim();
    }
   #endif
    String decoded;
    for(unsigned char c:bytes)decoded+=String::charToString(c);
    return decoded.trim();
}
void Studio::readTrackMix() {
    hits.clear(); // Discard handlers for the previous track indices before repaint.
    mixPage=0;mixDirty=false;
    trackRows.clear();
    auto file=songFile.withFileExtension("mix.json");
    auto saved=file.existsAsFile() && file.getSize()<128*1024 ? JSON::parse(file) : var();
    // Build 4 saved the track array directly. Keep those mixes readable.
    auto rows=saved.isArray()?saved:saved["tracks"];
    clickRow={"节拍器"_u,"木鱼"_u,65,true};
    if(saved["clickVolume"].isInt())clickRow.volume=jlimit(0,100,int(saved["clickVolume"]));
    songSpeed=double(saved["speed"]);
    if(!(songSpeed>=1./16 && songSpeed<=16.))songSpeed=1;
    for(auto& t:sequence->parts) {
        TrackRow row;
        auto title=midiText(t.name);
        auto instrument=midiText(t.instrument);
        auto patch=t.channel==9?"鼓组"_u:program(t.patch);
        if(sequence->splitChannels) {
            // A format-0 track name is commonly the song title.
            row.title=patch;
            row.caption="CH "+String(t.channel+1).paddedLeft('0',2);
        } else {
            auto multi=(t.channels&(t.channels-1))!=0;
            row.title=title.isNotEmpty()?title:instrument.isNotEmpty()?instrument:
                      multi?"音轨 "_u+String(t.source+1):patch;
            row.caption="T"+String(t.source+1).paddedLeft('0',2)+"  ·  "_u+
                        (multi?"多通道"_u:"CH "+String(t.channel+1).paddedLeft('0',2));
            if(row.title!=patch && !multi)row.caption+="  ·  "_u+patch;
        }
        if(auto* a=rows.getArray();a && a->size()==int(sequence->parts.size())) {
            auto& val=a->getReference(int(trackRows.size()));
            if(val["volume"].isInt())row.volume=jlimit(0,100,int(val["volume"]));
            row.muted=bool(val["muted"]);
            if(val["instrument"].isInt()) {
                int k=int(val["instrument"]);
                if(k>=0 && k<=0x7fffff && (k/128==128)==(t.channels==(1u<<9)))
                    row.instrument=k;
            }
        }
        trackRows.push_back(row);
    }
}
void Studio::saveTrackMix() {
    if(!mixDirty || !sequence || songFile==File())return;
    Array<var> data;
    for(auto& r:trackRows) {
        auto* item=new DynamicObject;
        item->setProperty("volume",r.volume);
        item->setProperty("muted",r.muted);
        item->setProperty("instrument",r.instrument);
        data.add(var(item));
    }
    auto* mix=new DynamicObject;
    mix->setProperty("tracks",var(data));
    mix->setProperty("speed",songSpeed);
    mix->setProperty("clickVolume",clickRow.volume);
    if(writeState(songFile.withFileExtension("mix.json"),var(mix)))mixDirty=false;
    else toast("无法保存音轨设置"_u);
}
void Studio::applyTrack(int i) {
    if(i<0)player.clickGain(clickRow.gain());
    else player.trackGain(i,trackRows[i].gain());
    mixDirty=true;later();repaint();
}
void Studio::changeSongBpm(int bpm) {
    if(!sequence)return;
    player.controlSong(Player::SongBpm,bpm);
    playback=player.songStatus();
    songSpeed=playback.speed;
    mixDirty=true;later();repaint();
}
void Studio::chooseSongBpm(R button) {
    StringArray choices;
    choices.add("恢复原速"_u);
    int selected=std::abs(playback.speed-1)<1e-6?0:-1;
    for(int bpm=20;bpm<=300;bpm+=5) {
        if(selected<0 && roundToInt(playback.bpm)==bpm)selected=choices.size();
        choices.add(String(bpm)+" BPM");
    }
    showMenu(button,choices,selected,[this,song=sequence](int i){
        if(sequence==song)changeSongBpm(i==0?0:15+i*5);
    });
}
void Studio::refreshSongs(){
    songs=home.getChildFile("Songs").findChildFiles(File::findFiles|File::ignoreHiddenFiles,false,"*.mid");
    songs.sort();
}
void Studio::pickSong(){
    if(busy)return;
   #if JUCE_IOS
    String pattern="*";
   #else
    String pattern="*.mid;*.midi";
   #endif
    chooser=std::make_unique<FileChooser>("导入 MIDI 歌曲"_u,File(),pattern,true,false,this);
    chooser->launchAsync(FileBrowserComponent::openMode|FileBrowserComponent::canSelectFiles,
        [weak=SafePointer<Studio>(this)](const FileChooser& c){
            if(weak && !c.getURLResults().isEmpty())
                weak->loadSong(c.getURLResults()[0],weak->songBank.font?weak->songBank:weak->font);
        });
}
void Studio::loadSong(URL source,Item sound,bool replaceBank){
    if(busy){toast("正在处理素材，请稍候"_u);return;}
    if(!sound.font) {toast("请选择可用音源"_u);return;}
    if(replaceBank && !sequence){songBank=sound;later();repaint();return;}
    if(!replaceBank && !source.getLocalFile().hasFileExtension("mid;midi")){
        toast("请选择 .mid 或 .midi 文件"_u);return;
    }
    songBusy=busy=true;batchSize=0;
    auto folder=home.getChildFile("Songs");
    auto prepared=std::make_shared<std::unique_ptr<SongDeck>>();
    const auto pro=root.getChildFile("Pro");
    pool.addJob([weak=SafePointer<Studio>(this),prepared,source,sound,replaceBank,folder,pro,
                 prior=sequence,current=songFile,origin=page]{
        bool ready=false;
        File local=current;
        std::shared_ptr<const MidiSong> song=prior;
        auto job=[&]() -> String {
            MemoryBlock data;
            if(!replaceBank){
                auto stream=source.createInputStream(URL::InputStreamOptions(URL::ParameterHandling::inAddress));
                if(!stream)return "无法打开歌曲，请先下载到本机"_u;
                stream->readIntoMemoryBlock(data,int(MidiSong::maxBytes+1));
                auto parsed=std::make_shared<MidiSong>();
                switch(MidiSong::read(data.getData(),data.getSize(),*parsed)){
                    case MidiSong::Error::none: break;
                    case MidiSong::Error::empty:return "这首 MIDI 没有可播放的音符"_u;
                    case MidiSong::Error::unsupported:return "请导出为 MIDI 格式 0 或 1"_u;
                    case MidiSong::Error::limit:return "歌曲超过 8 MiB 或事件过于密集"_u;
                    default:return "MIDI 文件不完整或格式有误"_u;
                }
                song=parsed;
            }
            auto voice=std::make_unique<Engine>();
            if(!loadVoice(*voice,sound))return "音源载入失败，请换一套音色库"_u;
            ready=pro.isDirectory() && voice->loadStudio(pro.getFullPathName().toStdString(),true);
            *prepared=std::make_unique<SongDeck>(song,std::move(voice));
            if(!replaceBank){
                if(!folder.createDirectory())return "无法创建歌曲目录"_u;
                auto name=File::createLegalFileName(source.getLocalFile().getFileNameWithoutExtension()).trim().substring(0,72);
                if(name.isEmpty() || name.startsWithChar('.'))name="MIDI";
                local=folder.getChildFile(name+".mid");
                if(local.existsAsFile()){
                    MemoryBlock saved;
                    if(local.getSize()==int64(data.getSize()) && local.loadFileAsData(saved) && saved==data)return {};
                    local=folder.getNonexistentChildFile(name,".mid");
                }
                if(!local.replaceWithData(data.getData(),data.getSize()))return "歌曲保存失败，请检查可用空间"_u;
            }
            return {};
        };
        auto error=job();
        MessageManager::callAsync([weak,prepared,sound,song,local,replaceBank,error,origin,ready]{
            if(!weak)return;
            auto& s=*weak.getComponent();
            s.songBusy=s.busy=false;
            if(error.isNotEmpty()){s.toast(error,4500);return;}
            const bool autoplay=!replaceBank && s.page==origin;
            if(autoplay && s.page!=5)s.switchTo(5);
            s.clearFingers();
            if(!replaceBank)s.saveTrackMix();
            s.songStudioReady=ready;
            s.songFile=local;s.songBank=sound;s.sequence=song;
            if(!replaceBank)s.readTrackMix();
            s.voiceTrack=-1;s.hits.clear();
            auto& engine=*(*prepared)->synth;
            s.indexInstruments(engine);
            bool missing=false;
            for(int i=0;i<int(s.trackRows.size());++i) {
                engine.setTrackGain(i,s.trackRows[i].gain());
                if(!engine.setInstrument(i,s.trackRows[i].instrument))missing=true;
            }
            if(missing)s.toast("当前音色库缺少部分音色，相关轨道暂时跟随原曲"_u,4000);
            (*prepared)->setSpeed(s.songSpeed);
            (*prepared)->synth->setClickGain(s.clickRow.gain());
            s.player.installSong(std::move(*prepared),replaceBank,autoplay);
            s.playback=s.player.songStatus();
            if(!replaceBank)s.refreshSongs();
            s.later();s.repaint();
        });
    });
}
void Studio::chooseBank(R r,bool arranger){
    if(busy)return;
    StringArray names;
    std::vector<Item> choices;
    int currentIndex=-1;
    for(auto& item:library.items)if(item.font){
        if(item.id==(!arranger && songBank.font?songBank:font).id)currentIndex=names.size();
        choices.push_back(item);
        names.add(item.name+(item.builtIn?String():"  ·  已导入"_u));
    }
    showMenu(r,names,currentIndex,[this,choices,arranger](int i){
        if(busy || i<0 || i>=int(choices.size()))return;
        if(arranger){
            if(choices[i].id==font.id)return;
            auto choice=library.find(choices[i].id);
            if(choice.font)load(style,choice,bpm);
        }else if(choices[i].id!=songBank.id)loadSong({},choices[i],true);
    });
}
static String songTime(double secs){
    int n=int(secs);
    return String(n/60)+":"+String(n%60).paddedLeft('0',2);
}
// The list comes from the loaded SoundFont, including its variation banks
// and drum kits. GM translations describe the two bundled melodic banks.
static String gmTitle(int n){
    static const StringArray titles=StringArray::fromTokens(
        "大钢琴|明亮钢琴|电声钢琴|酒吧钢琴|电钢琴 1|电钢琴 2|羽管键琴|古钢琴|"
        "钢片琴|钟琴|八音盒|颤音琴|马林巴|木琴|管钟|扬琴|"
        "拉杆风琴|打击风琴|摇滚风琴|教堂管风琴|簧风琴|手风琴|口琴|班多钮琴|"
        "尼龙弦吉他|钢弦吉他|爵士吉他|清音电吉他|闷音吉他|过载吉他|失真吉他|吉他泛音|"
        "原声贝斯|指弹贝斯|拨片贝斯|无品贝斯|击弦贝斯 1|击弦贝斯 2|合成贝斯 1|合成贝斯 2|"
        "小提琴|中提琴|大提琴|低音提琴|弦乐颤弓|弦乐拨奏|竖琴|定音鼓|"
        "弦乐合奏 1|弦乐合奏 2|合成弦乐 1|合成弦乐 2|合唱啊声|人声呜声|合成人声|乐队齐奏|"
        "小号|长号|大号|弱音小号|圆号|铜管合奏|合成铜管 1|合成铜管 2|"
        "高音萨克斯|中音萨克斯|次中音萨克斯|上低音萨克斯|双簧管|英国管|巴松管|单簧管|"
        "短笛|长笛|竖笛|排箫|吹瓶声|尺八|口哨|陶笛|"
        "方波主音|锯齿主音|汽笛主音|吹管主音|吉他主音|人声主音|五度主音|贝斯主音|"
        "新时代铺底|温暖铺底|复音铺底|合唱铺底|弓弦铺底|金属铺底|光环铺底|扫频铺底|"
        "雨滴|电影音效|水晶|氛围|明亮音效|精灵|回声|科幻|"
        "西塔琴|班卓琴|三味线|筝|卡林巴|风笛|民间提琴|唢呐|"
        "叮当铃|阿哥哥鼓|钢鼓|木鱼|太鼓|旋律鼓|合成鼓|反向镲|"
        "吉他滑弦|呼吸声|海浪|鸟鸣|电话铃|直升机|掌声|枪声"_u,"|","");
    return titles[n];
}
void Studio::indexInstruments(const Engine& engine) {
    static const StringArray groups=StringArray::fromTokens(
        "钢琴|键盘打击乐|风琴与手风琴|吉他|贝斯|弦乐与竖琴|合奏与人声|铜管|簧管与萨克斯|笛与箫|合成主音|合成铺底|合成音效|民族乐器|打击乐|环境音效"_u,"|","");
    voiceNames.clear();voiceGroups.clear();
    int last=-1;
    for(auto& p:engine.instruments()) {
        int bank=p.key/128,number=p.key%128;
        int group=bank?16+bank:number/8;
        if(last!=group) {
            auto title=bank==0?groups[group]:bank==128?"鼓组"_u:"扩展音色 · Bank "_u+String(bank);
            voiceGroups.push_back({title,bank==128,{}});
            last=group;
        }
        auto name=midiText(p.name);
        if(name.isEmpty())name="Program "+String(number+1);
        if(voiceNames.emplace(p.key,name).second)voiceGroups.back().keys.push_back(p.key);
    }
}
String Studio::voiceLabel(int track) const {
    int key=trackRows[track].instrument;
    if(key<0)return "跟随原曲"_u;
    auto it=voiceNames.find(key);
    if(it==voiceNames.end())return "原曲 · 缺音色"_u;
    return songBank.builtIn && key<128?gmTitle(key):it->second;
}
void Studio::chooseInstrument(int track,int key) {
    if(!sequence || track<0 || track>=int(trackRows.size()))return;
    if(key>=0 && (key/128==128)!=(sequence->parts[track].channels==(1u<<9)))return;
    if(!player.instrument(track,key)){toast("当前音色库中没有这个音色"_u);return;}
    trackRows[track].instrument=key;mixDirty=true;later();repaint();
}
void Studio::openInstruments(int track) {
    if(busy || !sequence || track<0 || track>=int(trackRows.size()))return;
    const auto& part=sequence->parts[track];
    const bool drums=part.channels==(1u<<9);
    int target=trackRows[track].instrument;
    if(target<0)target=(drums?128*128:0)+(playback.position>0?playback.programs[part.channel]:part.patch);
    voiceGroup=-1;voicePage=0;
    for(int g=0;g<int(voiceGroups.size());++g) {
        auto& group=voiceGroups[g];
        if(group.drums!=drums)continue;
        if(voiceGroup<0)voiceGroup=g;
        auto it=std::find(group.keys.begin(),group.keys.end(),target);
        if(it!=group.keys.end()){voiceGroup=g;voicePage=-1-int(it-group.keys.begin());break;}
    }
    if(voiceGroup<0){toast(drums?"当前音色库没有可选鼓组"_u:"当前音色库没有可选旋律音色"_u);return;}
    clearFingers();hits.clear();voiceTrack=track;
    if(trackRows[track].muted)toast("本轨已静音，取消静音后可听到新音色"_u);
    else if(!drums && (part.channels&(1u<<9)))toast("只替换本轨旋律，保留第 10 通道的鼓组"_u);
    repaint();
}
void Studio::drawInstruments(R area) {
    const int i=voiceTrack;
    const auto& track=trackRows[i];
    const auto& part=sequence->parts[i];
    const auto& group=voiceGroups[voiceGroup];
    const int gap=shortView?4:wide?12:7;
    auto header=area.removeFromTop(shortView?30:wide?49:40);
    btn(header.removeFromRight(wide?100:56),"完成"_u,[this]{voiceTrack=-1;hits.clear();repaint();},3,wide?18:15);
    header.removeFromRight(gap);
    btn(header.removeFromRight(wide?138:83),"跟随原曲"_u,[this,i]{chooseInstrument(i,-1);},track.instrument<0?1:6,wide?17:14);
    header.removeFromRight(gap);
    label(header,track.title,wide?23:17,white,true);
    area.removeFromTop(gap);
    auto nav=area.removeFromTop(shortView?30:wide?44:38);
    const int cols=portrait?2:4;
    const int lines=jlimit(1,portrait?5:3,(area.getHeight()-gap)/(shortView?34:wide?58:45));
    const int perPage=cols*lines;
    int pages=jmax(1,(int(group.keys.size())+perPage-1)/perPage);
    // A negative page encodes the initially selected preset until layout is known.
    if(voicePage<0)voicePage=(-1-voicePage)/perPage;
    voicePage=jlimit(0,pages-1,voicePage);
    if(pages>1) {
        auto turn=[&](int d){
            btn(nav.removeFromRight(wide?48:34),d>0?"›"_u:"‹"_u,[this,pages,d]{
                voicePage=(voicePage+pages+d)%pages;repaint();
            },6,22);
        };
        turn(1);label(nav.removeFromRight(50),String(voicePage+1)+"/"+String(pages),14,white,true,mid);
        turn(-1);nav.removeFromRight(gap);
    }
    if(wide){
        String detail=part.channels==(1u<<part.channel)?track.caption:"多通道"_u;
        label(nav.removeFromRight(nav.getWidth()/2),detail,15,dim,true,end);
    }
    auto browse=[this,nav,drums=group.drums]{
        StringArray names;std::vector<int> ids;int selected=-1;
        for(int g=0;g<int(voiceGroups.size());++g)if(voiceGroups[g].drums==drums) {
            if(g==voiceGroup)selected=names.size();
            names.add(voiceGroups[g].title);ids.push_back(g);
        }
        showMenu(nav,names,selected,[this,ids,song=sequence,bankId=songBank.id](int ix){
            if(sequence==song && bankId==songBank.id && voiceTrack>=0 && ix>=0 && ix<int(ids.size())){
                voiceGroup=ids[ix];voicePage=0;repaint();
            }
        });
    };
    if(group.drums)label(nav,"鼓组 · "_u+String(int(group.keys.size())),16,mint,true);
    else menuBtn(nav,group.title,browse,3);
    area.removeFromTop(gap);
    const int start=voicePage*perPage;
    area=area.withHeight(jmin(area.getHeight(),lines*(wide?84:shortView?48:70)));
    for(int n=0;n<perPage && start+n<int(group.keys.size());++n) {
        auto tile=cell(row(area,n/cols,lines,gap),n%cols,cols,gap);
        int key=group.keys[start+n];
        const bool on=track.instrument==key;
        auto full=voiceNames.at(key);
        auto main=songBank.builtIn && key<128?gmTitle(key):full;
        auto detail=String(key%128+1).paddedLeft('0',3);
        if(main!=full)detail+="  "+full;
        const int proPart=studioParts::songPart(group.drums?9:0,key/128,key%128);
        if(songStudioReady && proPart>=0 && (player.settings.songMask&(1<<proPart)))
            detail+="  · 专业"_u;
        box(tile,on?mint:isHot(tile)?Colour(0xff3a5a51):Colour(0xff26403a),9);
        auto txt=tile.reduced(7,2);
        if(txt.getHeight()>=41){
            auto subline=txt.removeFromBottom(txt.getHeight()*42/100);
            label(subline,detail,wide?14:12,on?ink:dim,false,mid);
        }
        label(txt,main,wide?18:15,on?ink:white,true,mid);
        tap(tile,[this,i,key]{chooseInstrument(i,key);});
    }
}
void Studio::drawSongMixer(R body) {
    const auto& playing=playback;
    const int count=int(trackRows.size());
    auto title=body.removeFromTop(shortView?34:wide?46:40);
    auto meta=shortView?title.removeFromRight(jmin(295,title.getWidth()/2)):body.removeFromTop(wide?39:36);
    if(shortView)meta.removeFromLeft(7);
    auto tempo=title.removeFromRight(wide?222:shortView?145:160);
    title.removeFromRight(8);
    int stepWidth=wide?48:shortView?34:38;
    btn(tempo.removeFromLeft(stepWidth).reduced(1,1),"−"_u,[this]{
        changeSongBpm(jmax(20,roundToInt(playback.bpm)-1));
    },6,21);
    btn(tempo.removeFromRight(stepWidth).reduced(1,1),"+",[this]{
        changeSongBpm(jmin(300,roundToInt(playback.bpm)+1));
    },6,21);
    btn(tempo.reduced(1,1),String(roundToInt(playing.bpm))+" BPM",[this,tempo]{
        chooseSongBpm(tempo);
    },std::abs(playing.speed-1)<1e-6?3:2,wide?18:15);
    label(title,songFile.getFileNameWithoutExtension(),wide?29:shortView?19:22,white,true);
    if(!shortView)body.removeFromTop(4);
    const int rows=jmax(1,body.getHeight()/(wide?46:shortView?32:46)-1);
    const int pages=(count+rows-1)/rows;
    mixPage=jlimit(0,jmax(0,pages-1),mixPage);
    if(pages>1){
        auto turn=[&](int d){
            auto b=meta.removeFromRight(wide?48:39);
            btn(b.reduced(1,2),d>0?"›"_u:"‹"_u,[this,d,pages]{
                mixPage=(mixPage+pages+d)%pages;repaint();
            },6,24);
        };
        turn(1);
        label(meta.removeFromRight(wide?68:52),String(mixPage+1)+"/"+String(pages),wide?16:13,white,true,mid);
        turn(-1);meta.removeFromRight(6);
    }
    btn(meta.removeFromRight(wide?82:54).reduced(0,2),"重置"_u,[this]{
        confirm("重置音轨混音？"_u,"恢复原曲音色与速度，音轨恢复 100% 并取消静音，节拍器恢复静音。"_u,
                [this,song=sequence]{
            if(sequence!=song)return;
            clickRow.volume=65;clickRow.muted=true;applyTrack(-1);
            changeSongBpm(0);
            for(int i=0;i<int(trackRows.size());++i) {
                chooseInstrument(i,-1);
                trackRows[i].volume=100;trackRows[i].muted=false;applyTrack(i);
            }
        });
    },6,wide?16:14);
    auto status=playing.playing?"播放中"_u:playing.position>=playing.duration?"已结束"_u:playing.position>0?"已暂停"_u:"就绪"_u;
    label(meta,status+"  ·  "_u+String(count)+(sequence->splitChannels?" 通道"_u:" 音轨"_u),wide?17:14,mint,true);
    int first=mixPage*rows;
    int height=jmin(wide?74:shortView?52:68,body.getHeight()/(1+jmin(count,rows)));
    // Keep the metronome pinned on every mixer page.
    for(int slot=-1;slot<jmin(count-first,rows);++slot) {
        int i=slot<0?-1:first+slot;
        auto rowBox=body.removeFromTop(height);
        auto& part=mixerRow(i);
        line(rowBox.removeFromTop(1),Colour(0xff2b4842));
        auto mute=rowBox.removeFromRight(wide?82:58);
        auto muteRect=mute.withSizeKeepingCentre(mute.getWidth(),jmin(wide?40:36,mute.getHeight()-2));
        auto toggle=[this,i]{mixerRow(i).muted=!mixerRow(i).muted;applyTrack(i);};
        btn(muteRect,part.muted?"已静音"_u:"静音"_u,toggle,part.muted?2:6,wide?16:14);
        tap(mute,toggle);
        auto volume=rowBox.removeFromRight(wide?73:48);
        label(volume,String(part.volume)+"%",wide?18:14,part.muted?dim:white,true,mid);
        auto name=rowBox.removeFromLeft(roundToInt(rowBox.getWidth()*(portrait?.5f:wide?.37f:.43f)));
        auto activity=name.removeFromLeft(wide?6:4).reduced(0,6);
        box(activity,Colour(0xff34534c),2);
        if(playing.playing) {
            int lit=roundToInt(activity.getHeight()*(i<0?playing.pulse:playing.levels[i])*part.gain());
            if(lit)box(activity.withTop(activity.getBottom()-lit),mint,2);
        }
        name.removeFromLeft(wide?13:7);
        if(i>=0 && wide) {
            auto select=rowBox.removeFromLeft(jmin(190,rowBox.getWidth()*43/100));
            rowBox.removeFromLeft(12);
            select=select.withSizeKeepingCentre(select.getWidth(),jmin(36,select.getHeight()-2));
            btn(select,"",[this,i]{openInstruments(i);},part.instrument<0?6:3);
            label(select.reduced(9,0),"音色 · "_u+voiceLabel(i)+"  ›"_u,15,part.instrument<0?white:ink,true,mid);
        }
        if(i>=0 && !wide)tap(name,[this,i]{openInstruments(i);});
        else tap(name,[this,i]{toast(mixerRow(i).title+"  ·  "_u+mixerRow(i).caption,3000);});
        auto textArea=name.withTrimmedRight(5);
        if(textArea.getHeight()>=38) {
            auto lines=textArea.withSizeKeepingCentre(textArea.getWidth(),jmin(wide?50:42,textArea.getHeight()));
            label(lines.removeFromTop(lines.getHeight()*56/100),part.title,wide?19:16,part.muted?dim:white,true);
            if(i>=0 && !wide)label(lines,"音色 · "_u+voiceLabel(i)+" ›"_u,13,mint,true);
            else label(lines,part.caption,wide?14:12,dim,false);
        } else {
            if(i>=0 && !wide){
                auto select=textArea.removeFromRight(textArea.getWidth()/2);
                label(select,(part.instrument<0?"换音色"_u:voiceLabel(i))+" ›"_u,13,mint,true,end);
                textArea.removeFromRight(4);
            }
            label(textArea,part.title,15,part.muted?dim:white,true);
        }
        auto slider=rowBox.reduced(8,0).withSizeKeepingCentre(rowBox.getWidth()-16,6);
        const int x=slider.getX()+roundToInt(slider.getWidth()*part.volume*.01f);
        box(slider,Colour(0xff385650),3);
        if(part.volume)box(slider.withRight(x),part.muted?sub:mint,3);
        canvas->setColour(part.muted?dim:white);
        canvas->fillEllipse(float(x-7),float(slider.getCentreY()-7),14,14);
        tap(rowBox,[]{},[this,i,slider](float xPos){
            mixerRow(i).volume=jlimit(0,100,roundToInt(100*(xPos-slider.getX())/slider.getWidth()));
            applyTrack(i);
        });
    }
}
void Studio::drawSong(R r){
    const bool has=sequence!=nullptr;
    const int gap=shortView?6:wide?16:10;
    const auto& playing=playback;
    if(wide)r=r.withSizeKeepingCentre(jmin(980,r.getWidth()),r.getHeight()-16);
    if(songSounds){
        auto bar=r.removeFromTop(shortView?35:wide?48:44);
        btn(bar.removeFromRight(wide?102:62),"完成"_u,[this]{songSounds=false;hits.clear();},1,16);
        if(has){
            bar.removeFromRight(8);
            btn(bar.removeFromRight(wide?106:62),playing.playing?"暂停"_u:"播放"_u,
                [this]{player.controlSong(Player::Toggle);},2,16);
        }
        label(bar,"歌曲 · 音源设置"_u,wide?23:17,ink,true);
        r.removeFromTop(gap);
        drawSoundSettings(r,true);
        return;
    }
    auto header=r.removeFromTop(shortView?35:wide?48:44);
    btn(header.removeFromRight(wide?168:portrait?78:111),portrait?"+ 导入"_u:"+ 导入 MIDI"_u,[this]{pickSong();},2,wide?18:15);
    header.removeFromRight(portrait?5:gap);
    btn(header.removeFromRight(wide?154:portrait?81:115),"在线曲库"_u,[this]{if(!busy)cloudOpen(true);},1,wide?18:15);
    header.removeFromRight(portrait?5:gap);
    if(has){
        btn(header.removeFromRight(wide?86:54),"移除"_u,[this]{
            if(busy)return;
            auto file=songFile;
            confirm("移除这首歌曲？"_u,"只移除 MaoJam 中的副本，原文件不会改变。"_u,[this,file]{
                if(busy || songFile!=file)return;
                if(!file.deleteFile()){toast("无法移除这首歌曲"_u);return;}
                clearFingers();hits.clear();file.withFileExtension("mix.json").deleteFile();
                voiceTrack=-1;trackRows.clear();mixDirty=false;
                player.controlSong(Player::Clear);sequence.reset();songFile=File();
                playback={};refreshSongs();repaint();
            });
        },4,14);
        header.removeFromRight(gap);
    }
    auto list=header;
    menuBtn(list,portrait && has?"我的歌曲"_u:songs.isEmpty()?"本地歌曲"_u:"我的歌曲  ·  "_u+String(songs.size()),[this,list]{
        StringArray titles;
        for(auto& f:songs)titles.add(f.getFileNameWithoutExtension());
        titles.add("试听 · 爵士吉他"_u);
        showMenu(list,titles,songs.indexOf(songFile),[this,files=songs](int i){
            if(i<0 || i>files.size())return;
            auto file=i==files.size()?root.getChildFile("Jazz-Cafe.mid"):files[i];
            loadSong(URL(file),songBank.font?songBank:font);
        });
    });
    r.removeFromTop(gap);
    auto options=r.removeFromBottom(shortView?39:wide?58:104);
    auto bankArea=portrait?options.removeFromTop(46):options.removeFromLeft(options.getWidth()/2);
    if(portrait)options.removeFromTop(10);else options.removeFromLeft(24);
    btn(bankArea.removeFromLeft(wide?128:89),"音源设置"_u,[this]{
        if(!busy){songSounds=true;voiceTrack=-1;hits.clear();}
    },3,wide?18:15);
    bankArea.removeFromLeft(6);
    menuBtn(bankArea,songBank.font?songBank.name:font.name,[this,bankArea]{chooseBank(bankArea);});
    level(options,0,"总音量"_u,!wide);
    r.removeFromBottom(gap);
    auto controls=r.removeFromBottom(shortView?40:wide?62:53);
    r.removeFromBottom(gap);
    box(r,dark,wide?22:15);
    if(!has){
        const int cy=r.getCentreY();
        label(r.withY(cy-(shortView?48:72)).withHeight(shortView?28:44),"MIDI 歌曲"_u,wide?36:24,white,true,mid);
        label(r.withY(cy-(shortView?18:22)).withHeight(26),
              "选择 .mid 或 .midi 文件，导入后自动播放"_u,wide?19:15,mint,false,mid);
        auto openBtn=r.withSizeKeepingCentre(wide?220:173,shortView?32:46).withY(cy+(shortView?12:25));
        btn(openBtn,"选择 MIDI 文件"_u,[this]{pickSong();},3,17);
        btn(controls,"试听爵士吉他  ·  Jazz Café"_u,[this]{
            loadSong(URL(root.getChildFile("Jazz-Cafe.mid")),songBank.font?songBank:font);
        },1,wide?18:15);
        return;
    }
    auto body=r.reduced(wide?28:14,shortView?4:wide?16:10);
    auto progress=body.removeFromBottom(shortView?38:wide?50:46);
    if(voiceTrack>=0)drawInstruments(shortView?body.withBottom(progress.getBottom()):body);
    else drawSongMixer(body);
    if(voiceTrack<0 || !shortView) {
        double time=scrub>=0?scrub:playing.position;
        auto times=progress.removeFromBottom(20);
        label(times,songTime(time/playing.speed),16,white,true);
        label(times,songTime(playing.duration/playing.speed),16,dim,true,end);
        songTrack=progress;
        auto bar=progress.reduced(8,0).withSizeKeepingCentre(progress.getWidth()-16,6);
        const int x=bar.getX()+roundToInt(bar.getWidth()*time/playing.duration);
        box(bar,Colour(0xff47625c),3);
        if(x>bar.getX())box(bar.withRight(x),hot,3);
        canvas->setColour(white);
        canvas->fillEllipse(float(x-7),float(bar.getCentreY()-7),14,14);
        tap(progress,[]{},[this,bar](float p){
            scrub=playback.duration*jlimit(0.,1.,double(p-bar.getX())/bar.getWidth());repaint();
        });
    }
    int side=(controls.getWidth()-4*6)*2/11;
    auto take=[&](int w){auto b=controls.removeFromLeft(w);controls.removeFromLeft(6);return b;};
    btn(take(side),"停止"_u,[this]{player.controlSong(Player::Stop);},4,16);
    btn(take(side),"−10s"_u,[this]{player.controlSong(Player::Seek,playback.position-10*playback.speed);},0,16);
    btn(take(controls.getWidth()-2*(side+6)),playing.playing?"暂停"_u:"播放"_u,[this]{player.controlSong(Player::Toggle);},2,19);
    btn(take(side),"+10s",[this]{player.controlSong(Player::Seek,playback.position+10*playback.speed);},0,16);
    btn(controls,"循环"_u,[this]{player.controlSong(Player::Repeat);},playing.repeat?1:4,15);
}
