// SPDX-License-Identifier: AGPL-3.0-only
// Included by Studio.cpp. Requests run on the existing loader thread.
static String cloudMessage(int code){
    if(code==401 || code==403)return "需要有效的设备授权"_u;
    if(code==409 || code==410)return "下载凭证已用过或已过期，请刷新列表"_u;
    if(code==429)return "操作过于频繁或已达到今日限额，请稍后重试"_u;
    if(code==422)return "该曲目无法解析"_u;
    if(code==507)return "缓存写入失败，请检查本机空间"_u;
    if(code==502)return "数据校验失败，未保存文件"_u;
    return "连接失败，可返回播放本地歌曲"_u;
}
static const StringArray cloudCats={"全部分类"_u,"01 流行歌曲"_u,"02 古典与器乐"_u,"05 鼓组与节奏"_u};
static const StringArray cloudDur={"全部时长"_u,"不足 30 秒"_u,"30–59 秒"_u,"1 分钟以上"_u,"3 分钟以上"_u};
static const StringArray cloudBpm={"全部 BPM"_u,"低于 80"_u,"80–99"_u,"100–119"_u,"120–139"_u,"140 以上"_u};
void Studio::cloudOpen(bool on){
    clearFingers();hits.clear();voiceTrack=-1;
    online=on;cloudWait=false;cloudResize=0;++cloudSerial;
    cloudSearch.setVisible(on);resized();grabKeyboardFocus();
    if(on)cloudList(cloudPage);
    else refreshSongs();
    repaint();
}
void Studio::cloudImport(){
    if(cloudWait)return;
    chooser=std::make_unique<FileChooser>("导入本机授权文件"_u,File(),"*",true,false,this);
    chooser->launchAsync(FileBrowserComponent::openMode|FileBrowserComponent::canSelectFiles,
        [w=SafePointer<Studio>(this)](const FileChooser& c){
            if(!w || c.getURLResults().isEmpty())return;
            auto in=c.getURLResults()[0].createInputStream(URL::InputStreamOptions(URL::ParameterHandling::inAddress));
            MemoryBlock key;
            if(in)in->readIntoMemoryBlock(key,129);
            if(key.getSize()<64 || key.getSize()>128 ||
               !cloud::storeKey(w->home,key.toString().trim())) {w->toast("无效授权文件"_u);return;}
            w->cloudList(0);
        });
}
void Studio::cloudReset(){
    if(cloudWait)return;
    cloudSearch.clear();cloudFolder.clear();cloudParents.clear();
    cloudCat=cloudTempo=cloudDuration=0;cloudTree=true;cloudList(0);
}
void Studio::cloudFind(){
    if(cloudWait)return;
    grabKeyboardFocus();
    cloudTree=cloudSearch.getText().trim().isEmpty();cloudList(0);
}
void Studio::cloudEnter(var item){
    if(cloudWait || !online)return;
    const int cat=int(item["cat"]);
    if(cat!=1 && cat!=2 && cat!=5)return;
    cloudParents.add(cloudPage);
    cloudCat=cat==5?3:cat;
    cloudFolder=item["path"].toString();
    cloudTree=true;cloudList(0);
}
void Studio::cloudUp(int levels){
    if(cloudWait || !online)return;
    int pageBefore=0;
    while(levels-->0 && cloudCat!=0){
        pageBefore=cloudParents.isEmpty()?0:cloudParents.removeAndReturn(cloudParents.size()-1);
        if(cloudFolder.isEmpty())cloudCat=0;
        else if(!cloudFolder.containsChar('/'))cloudFolder.clear();
        else cloudFolder=cloudFolder.upToLastOccurrenceOf("/",false,false);
    }
    cloudTree=true;cloudList(pageBefore);
}
void Studio::cloudList(int index){
    if(!online || cloudWait)return;
    cloudResize=0;cloudPage=jmax(0,index);cloudWait=true;cloudError=0;cloudResults=var();repaint();
    auto req=cloud::request({{"cat",cloudCat==3?5:cloudCat},{"q",cloudSearch.getText().trim()},
        {"folder",cloudFolder},{"view",cloudTree?"tree":"songs"},{"tempo",cloudTempo},{"duration",cloudDuration},{"page",cloudPage},{"limit",cloudLimit}});
    pool.addJob([w=SafePointer<Studio>(this),req,folder=home,serial=++cloudSerial]{
        var payload;
        int code=cloud::browse(folder,req,payload);
        MessageManager::callAsync([w,serial,code,payload]{
            if(!w || w->cloudSerial!=serial)return;
            w->cloudWait=false;w->cloudError=code==200?0:code;w->cloudResults=payload;
            if(code==200 && w->cloudPage>0 && payload["items"].size()==0)w->cloudList(0);
            w->repaint();
        });
    });
}
void Studio::cloudPlay(var item){
    if(busy || cloudWait || !online)return;
    cloudWait=true;repaint();
    pool.addJob([w=SafePointer<Studio>(this),item,folder=home,serial=++cloudSerial]{
        File file;
        int code=cloud::fetch(folder,item,file);
        MessageManager::callAsync([w,serial,code,file]{
            if(!w)return;
            if(w->cloudSerial!=serial){if(file.existsAsFile())w->refreshSongs();return;}
            w->cloudWait=false;
            if(code!=200){w->cloudError=code;w->repaint();return;}
            w->cloudOpen(false);
            w->loadSong(URL(file),w->songBank.font?w->songBank:w->font);
        });
    });
}
void Studio::cloudLayout(){
    auto a=bounds.withTrimmedTop(wide?66:45);
    int h=shortView?32:wide?46:40;
    if(wide || shortView) {
        a=a.removeFromTop(h);a.removeFromLeft(wide?325:148);
    } else {a.removeFromTop(h+7);a=a.removeFromTop(h);}
    a.removeFromRight(wide?98:70);
    cloudSearch.setBounds(a);
    int usable=bounds.getHeight()-(wide?66:45)-h*(portrait?4:3)-(portrait?28:21)-h-7;
    int next=jlimit(1,24,usable/(wide?59:shortView?42:55));
    if(next!=cloudLimit){
        int first=cloudPage*cloudLimit;
        cloudLimit=next;cloudPage=first/next;
        if(online)cloudResize=Time::getMillisecondCounterHiRes()+300;
    }
}
void Studio::drawCloud(R r) {
    int h=shortView?32:wide?46:40;
    auto head=r.removeFromTop(h);
    btn(head.removeFromLeft(wide?115:80),"‹ 歌曲"_u,[this]{cloudOpen(false);},4,16);
    head.removeFromLeft(9);
    auto searchArea=portrait?r.withTrimmedTop(7).removeFromTop(h):head;
    if(portrait)r.removeFromTop(h+7);
    if(!portrait)head.setRight(cloudSearch.getX()-4);

    if(portrait){
        auto refresh=head.removeFromRight(65);
        btn(refresh,"重置"_u,[this]{cloudReset();},4,14);
    }
    label(head,"在线曲库"_u,wide?24:shortView?14:20,ink,true,mid);
    btn(searchArea.removeFromRight(wide?90:63),"搜索"_u,[this]{cloudFind();},2,16);
    r.removeFromTop(7);
    auto filters=r.removeFromTop(h);
    for(int i=0;i<3;++i) {
        auto b=cell(filters,i,3,6);
        auto names=i==0?cloudCats:i==1?cloudDur:cloudBpm;
        int current=i==0?cloudCat:i==1?cloudDuration:cloudTempo;
        menuBtn(b,names[current],[this,b,names,current,i]{
            if(cloudWait)return;
            showMenu(b,names,current,[this,i](int v){
                if(!online || cloudWait)return;
                if(i==0){cloudFolder.clear();cloudParents.clear();cloudTree=true;}
                (i==0?cloudCat:i==1?cloudDuration:cloudTempo)=v;
                cloudList(0);
            });
        },current?3:0);
    }
    r.removeFromTop(7);
    auto trail=r.removeFromTop(h);
    r.removeFromTop(7);
    if(!portrait){
        btn(trail.removeFromRight(wide?80:60),"重置"_u,[this]{cloudReset();},4,15);
        trail.removeFromRight(6);
    }
    btn(trail.removeFromRight(wide?128:85),cloudTree?"全部曲目"_u:"浏览目录"_u,[this]{
        if(!cloudWait){cloudTree=!cloudTree;cloudList(0);}
    },cloudTree?1:3,15);
    trail.removeFromRight(6);
    if(cloudCat==0){
        label(trail,cloudTree?"全部目录"_u:"全库曲目"_u,wide?19:16,ink,true);
    }else{
        btn(trail.removeFromLeft(wide?95:70),"‹ 上一级"_u,[this]{cloudUp(1);},4,15);
        trail.removeFromLeft(6);
        StringArray path={"全部目录"_u,cloudCats[cloudCat]};
        if(cloudFolder.isNotEmpty())path.addArray(StringArray::fromTokens(cloudFolder,"/",""));
        auto caption=wide?path.joinIntoString("  ›  ",1):path[path.size()-1];
        menuBtn(trail,caption,[this,trail,path]{
            if(!cloudWait)showMenu(trail,path,path.size()-1,[this,path](int v){
                if(v+1<path.size())cloudUp(path.size()-1-v);
            });
        },0);
    }
    auto foot=r.removeFromBottom(h);r.removeFromBottom(7);
    int total=int(cloudResults["total"]),pages=jmax(1,(total+cloudLimit-1)/cloudLimit);
    int sw=wide?105:64;
    btn(foot.removeFromLeft(sw),"上一页"_u,[this]{if(cloudPage>0)cloudList(cloudPage-1);},cloudPage>0?1:4,15);
    btn(foot.removeFromRight(sw),"下一页"_u,[this,pages]{if(cloudPage+1<pages)cloudList(cloudPage+1);},cloudPage+1<pages?1:4,15);
    label(foot,cloudWait?"正在读取…"_u:cloudResults.getProperty("matches",total).toString()+" 首   ·   "_u+String(cloudPage+1)+" / "+String(pages),wide?17:14,ink,true,mid);
    box(r,dark,14);
    if(cloudResize>0 || cloudWait || cloudError || !total){
        auto cy=r.getCentreY();
        label(r.withY(cy-(cloudError?34:14)).withHeight(28),(cloudWait || cloudResize>0)?"正在读取曲库…"_u:cloudError?cloudMessage(cloudError):"未找到匹配曲目"_u,wide?19:15,white,true,mid);
        bool need=cloudError==401 || cloudError==403;
        if(cloudError)btn(r.withSizeKeepingCentre(160,shortView?30:42).withY(cy+1),need?"导入设备授权"_u:"刷新列表"_u,[this,need]{if(need)cloudImport();else cloudList(cloudPage);},3,16);
        return;
    }
    auto items=cloudResults["items"];
    int rh=jmin(wide?74:64,r.getHeight()/jmax(1,items.size()));
    for(int i=0;i<items.size();++i){
        auto item=items[i];
        auto row=r.removeFromTop(rh).reduced(wide?18:10,0);
        if(i)line(row.removeFromTop(1),Colour(0xff325049));
        if(bool(item["folder"])){
            auto area=row.reduced(0,3);
            if(isHot(area))box(area,Colour(0xff29534b),8);
            tap(area,[this,item]{cloudEnter(item);});
            auto icon=row.removeFromLeft(wide?46:33);
            int y=icon.getCentreY();
            box(R(icon.getX()+2,y-8,11,8),mint,2);
            box(R(icon.getX()+2,y-5,wide?25:21,14),mint,3);
            label(row.removeFromRight(18),"›"_u,24,mint,true,end);
            label(row.removeFromRight(wide?135:74),item["count"].toString()+" 首"_u,wide?17:14,dim,true,end);
            label(row,item["title"].toString(),wide?20:16,white,true);
            continue;
        }
        auto b=row.removeFromRight(wide?122:80);
        bool local=cloud::cachedFile(home,item).existsAsFile();
        btn(b.withSizeKeepingCentre(b.getWidth(),jmin(40,rh-6)),local?"本地播放"_u:"缓存播放"_u,
            [this,item]{cloudPlay(item);},local?6:3,wide?17:14);
        row.removeFromRight(9);
        auto code=String(int(item["id"])).paddedLeft('0',6);
        auto info=(double(item["sec"])>=0?songTime(double(item["sec"])):"--:--")+"   "+
                 String(roundToInt(double(item["bpm"])))+" BPM   "+item["tracks"].toString()+" 轨"_u;
        if(wide) {
            label(row.removeFromLeft(95),code,16,mint,true);
            label(row.removeFromRight(251),info,16,dim,true,end);
        }
        auto name=row.removeFromTop(row.getHeight()*55/100);
        label(name,item["title"].toString(),wide?19:16,white,true);
        auto sub=item["sub"].toString();
        auto leaf=sub.containsChar('/')?sub.fromLastOccurrenceOf("/",false,false):sub;
        if(!wide && !cloudTree)info=leaf+"  ·  "+String(roundToInt(double(item["bpm"])))+" BPM";
        auto detail=wide?sub.replace("/"," › "):code+"   "+info;
        if(!cloudTree){
            // Open the containing folder from a flat search result.
            tap(row.getUnion(name),[this,item,sub]{
                if(!online || cloudWait)return;
                cloudSearch.clear();cloudParents.clear();
                cloudCat=int(item["cat"])==5?3:int(item["cat"]);
                cloudFolder=sub;cloudTree=true;cloudList(0);
            });
            detail+="  ›";
        }
        label(row,detail,wide?15:13,cloudTree?dim:mint);
    }
}
