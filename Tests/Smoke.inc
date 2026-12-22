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
            snap("02-playing");showLibrary(false);snap("03-library");switchTo(2);snap("04-mix");switchTo(3);snap("05-midi");switchTo(4);snap("06-help");
            credentials(0);snap("07-notices");switchTo(0);
            dir.getChildFile("status.txt").replaceWithText(String(state.status.playing)+" / "+String(high)+" / "+String(state.samples)+" / "+String(state.status.chord_name)+" / "+player.error+" / "+String(library.items.size()));
            player.panic();
           #if JUCE_MAC
            JUCEApplication::getInstance()->systemRequestedQuit();
           #else
            stopTimer();
           #endif
        }
    }
#endif
