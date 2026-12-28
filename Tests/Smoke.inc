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
       #if JUCE_MAC
        // Opt-in, silent device checks. No tones or MIDI are sent.
        const auto testDevice=SystemStats::getEnvironmentVariable("MAOJAM_QA_OUTPUT",{});
        if(testDevice.isNotEmpty()){
            auto log=dir.getChildFile("output.txt");
            static uint64_t before=0;
            static String original;
            auto check=[&](String name,bool ok){
                log.appendText(name+(ok?" OK":" FAILED")+" | "+player.activeOutput()+" | "+String(player.activePair())+"\n");
            };
            ++frame;
            if(frame==12){
                original=player.systemOutput();switchTo(4);
                log.replaceWithText(player.outputNames(true).joinIntoString(" / ")+"\n");
                check("Follow default",original.isNotEmpty() && player.activeOutput()==original);
                snap("output-default");
                check("Reject missing",!player.selectOutput("MaoJam missing output test",0) && player.activeOutput()==original);
                check("Select second pair",player.outputChannels()>=4 && player.selectOutput(original,1) && player.activePair()==1);
                check("Persist pair",int(current()["outputPair"])==1 && current()["audioOutput"].toString()==original);
                before=player.get().samples;
            }
            if(frame==24){
                check("Pair streaming",player.get().samples>before && player.activePair()==1);
                snap("output-pair");
                check("Select named",player.selectOutput(testDevice,0) && player.activeOutput()==testDevice);
                before=player.get().samples;
            }
            if(frame==36){
                check("Device streaming",player.get().samples>before && player.activeOutput()==testDevice);
                snap("output-named");
                check("Reject invalid pair",!player.selectOutput(testDevice,511) && player.activeOutput()==testDevice);
                player.start();
                check("Restore preference",player.activeOutput()==testDevice);
                player.settings.audioOutput="MaoJam missing output test";player.checkOutput(true);
                check("Fallback",player.activeOutput()==original && player.settings.audioOutput.isNotEmpty());
                snap("output-fallback");
                check("Return to default",player.selectOutput({},0) && player.settings.audioOutput.isEmpty());
                before=player.get().samples;
            }
            if(frame==48){
                check("Default unchanged",player.systemOutput()==original && player.activeOutput()==original && player.get().samples>before);
                JUCEApplication::getInstance()->systemRequestedQuit();
            }
            return;
        }
       #endif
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
