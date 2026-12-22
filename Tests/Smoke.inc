// Included only in the local QA configuration. Use isolated application support.
#if MAOJAM_QA && (JUCE_MAC || JUCE_IOS)
    static int frame=0;
    static float high=0;
    if (!busy && player.ready()) {
        const auto dir=File::getSpecialLocation(File::tempDirectory).getChildFile("MaoJam-QA-Results");
        dir.createDirectory();
        auto snap=[&](String name){
            auto image=createComponentSnapshot(getLocalBounds());
            auto f=dir.getChildFile(name+".png");FileOutputStream out(f);
            out.setPosition(0);out.truncate();PNGImageFormat().writeImageToStream(image,out);out.flush();
        };
        if(++frame==12) {snap("01-play");togglePlay();}
        high=jmax(high,state.peak);
        if(frame==36){trigger(2);player.cmd(SRA_CMD_FILL_B);main=1;}
        if(frame==52){
            snap("02-playing");showLibrary(false);snap("03-library");switchTo(2);snap("04-mix");
            if(studioReady){
                const auto mask=player.settings.studioMask;
                setStudioMask(9);snap("04-mixed");
                jassert(int(current()["studioMask"])==9);
               #if JUCE_MAC
                const auto oldBounds=bounds;
                bounds={12,5,351,647};wide=false;portrait=true;shortView=false;
                snap("04-portrait");
                bounds={12,5,780,314};portrait=false;shortView=true;
                snap("04-landscape");
                bounds=oldBounds;resized();
               #endif
                setStudioMask(mask);
            }
            switchTo(3);snap("05-midi");switchTo(4);snap("06-help");
            credentials(0);snap("07-notices");switchTo(0);
            dir.getChildFile("status.txt").replaceWithText(String(state.status.playing)+" / "+String(high)+" / "+String(state.samples)+" / "+String(state.status.chord_name)+" / "+player.error+" / "+String(library.items.size()));
            switchTo(5);snap("08-songs");
            loadSong(URL(root.getChildFile("Jazz-Cafe.mid")),font);
        }
        if(frame==72){
            snap("09-song-mixer");
            songSounds=true;setStudioMask(1<<studioParts::jazz,true);
            snap("10-song-sounds");
            dir.getChildFile("song-status.txt").replaceWithText(String(int(songStudioReady))+" / "+String(player.settings.songMask)+" / "+String(trackRows.size())+" / "+String(playback.position));
           #if JUCE_MAC
            bounds={12,5,351,647};wide=false;portrait=true;shortView=false;
            snap("11-song-portrait");
            bounds={12,5,780,314};portrait=false;shortView=true;
            snap("12-song-landscape");
            resized();
           #endif
            player.panic();
           #if JUCE_MAC
            JUCEApplication::getInstance()->systemRequestedQuit();
           #else
            stopTimer();
           #endif
        }
    }
#endif
