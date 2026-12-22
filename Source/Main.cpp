// SPDX-License-Identifier: AGPL-3.0-only
#include "Studio.h"
namespace jam {
class MainWindow final:public DocumentWindow{
public:
    MainWindow(File assets,File data):DocumentWindow("MaoJam",Colour(0xfff5f2ea),allButtons){
        setUsingNativeTitleBar(true);
        auto* studio=new Studio(assets,data);
        setContentOwned(studio,true);
       #if JUCE_IOS
        setFullScreen(true);
       #else
        setResizable(true,false);
        setResizeLimits(870,640,2100,1450);
        auto area=Desktop::getInstance().getDisplays().getPrimaryDisplay()->userBounds;
        centreWithSize(jmin(1152,(int)area.getWidth()-70),jmin(794,(int)area.getHeight()-66));
       #endif
        setVisible(true);
        studio->grabKeyboardFocus();
    }
    void closeButtonPressed() override {JUCEApplication::getInstance()->systemRequestedQuit();}
};
class App final:public JUCEApplication{
public:
    const String getApplicationName() override{return "MaoJam";}
    const String getApplicationVersion() override{return MAOJAM_VERSION;}
    bool moreThanOneInstanceAllowed() override{return false;}
    void initialise(const String&) override {
        auto bundle=File::getSpecialLocation(File::currentApplicationFile);
       #if JUCE_MAC
        bundle=bundle.getChildFile("Contents/Resources");
       #elif !JUCE_IOS
        bundle=bundle.getSiblingFile("Resources");
       #endif
        auto storage=File::getSpecialLocation(File::userApplicationDataDirectory).getChildFile("Application Support/MaoJam");
       #if MAOJAM_QA
        storage=File::getSpecialLocation(File::tempDirectory).getChildFile("MaoJam-QA-"+Uuid().toString());
       #endif
        storage.createDirectory();
        window=std::make_unique<MainWindow>(bundle,storage);
    }
    void shutdown() override {window.reset();}
    void systemRequestedQuit() override {quit();}
    void suspended() override {if(window)static_cast<Studio*>(window->getContentComponent())->suspend();}
    void resumed() override {if(window)static_cast<Studio*>(window->getContentComponent())->resume();}
    void anotherInstanceStarted(const String&) override{if(window)window->toFront(true);}
private:
    std::unique_ptr<MainWindow> window;
};
}
START_JUCE_APPLICATION(jam::App)
