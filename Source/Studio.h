// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include "Player.h"
#include "Library.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include <map>
namespace jam {
inline String operator""_u(const char* s,size_t n){ return String::fromUTF8(s,(int)n); }
using R=Rectangle<int>;
using Fn=std::function<void()>;
struct Pad {int root=0,type=0,bass=-1;};
struct Studio final:Component,Timer,FileDragAndDropTarget{
    Studio(File resources,File data);
    ~Studio() override;
    void paint(Graphics&) override;
    void resized() override;
    void timerCallback() override;
    void mouseDown(const MouseEvent&) override;
    void mouseDrag(const MouseEvent&) override;
    void mouseUp(const MouseEvent&) override;
    void mouseMove(const MouseEvent&) override;
    void mouseExit(const MouseEvent&) override;
    void mouseWheelMove(const MouseEvent&,const MouseWheelDetails&) override;
    bool keyPressed(const KeyPress&) override;
    bool isInterestedInFileDrag(const StringArray&) override{return true;}
    void filesDropped(const StringArray&,int,int) override;
    void visibilityChanged() override;
    void focusLost(FocusChangeType) override;
    void suspend();
    void resume();
    void save();
private:
    struct Hit{R r;Fn click;std::function<void(float)> drag;};
   #if JUCE_IOS
    Fn afterFirstPaint;
    std::unique_ptr<Component> routePicker;
    R routeBounds() const;
   #else
    void chooseOutput(R);
    void choosePair(R);
   #endif
    std::vector<Hit> hits;
    std::map<int,int> fingers;
    std::map<int,Hit> touches;
    Player player;
    State state;
    File root,home;
    Library library;
    Item style,font;
    Image logo;
    std::unique_ptr<FileChooser> chooser;
    TextEditor search,cloudSearch;
    bool online=false,cloudWait=false;
    int cloudSerial=0,cloudCat=0,cloudDuration=0,cloudTempo=0;
    int cloudPage=0,cloudError=0,cloudLimit=8;
    double cloudResize=0;
    var cloudResults;
    bool cloudTree=true;
    String cloudFolder;
    Array<int> cloudParents;
    void cloudFind();
    void cloudEnter(var);
    void cloudUp(int);
    void cloudReset();
    void cloudOpen(bool);
    void cloudLayout();
    void cloudList(int);
    void cloudImport();
    void cloudPlay(var);
    void drawCloud(R);
    std::unique_ptr<TextEditor> licence;
    std::unique_ptr<MidiDeviceListConnection> connection;
    ThreadPool pool{1};
    Graphics* canvas=nullptr;
    R bounds,viewport,keyboard;
    std::vector<std::pair<R,int>> keys;
    String message,selected,hoverId;
    String styleFilter;
    int page=0,bank=0,key=0,which=0,main=0,bars=4,oct=4,bpm=98;
    bool busy=false,portrait=false,wide=false,shortView=false,numbers=false,showKeys=false,sounds=false;
    int64 expiry=0,saveTime=0;
    bool midiLight=false;
    double lastTap=0;
    float scroll=0,scrollMax=0;
    int viewDownY=0,listFinger=-1;
    float startScroll=0;
    int mouseX=-1,mouseY=-1;
    std::array<Pad,20> pads;
    std::array<Pad,20> custom;
    StringArray fav;
    std::shared_ptr<std::atomic<int>> progress;
    int batchSize=0;
    std::unique_ptr<Component> modal;
    void initPads(int);
    void trigger(int);
    void changeKey(int);
    void changeBpm(int);
    void togglePlay();
    void recording();
    void scene(bool,int);
    void showMenu(R, StringArray, int, std::function<void(int)>,int first=0);
    void edit(R,int,int);
    void showLibrary(bool);
    void switchTo(int);
    void popupInfo();
    void credentials(int);
    void toast(String text,int ms=2800);
    void confirm(String,String,Fn);
    void later(){saveTime=Time::currentTimeMillis()+450;}
    void load(Item,Item,int,bool=false);
    void loadState(var,bool);
    var current();
    void pick(bool folder=false);
    void processFiles(Array<URL>,int op=0,String id={});
    void use(Item);
    int settingsReturn=0;
    int outputTick=0;
    String routeName;
    double routeRate=0;
    void drawOutput(R);
    void drawHeader(R);
    static bool loadVoice(Engine&,const Item&);
    void pickSong();
    void loadSong(URL,Item,bool replaceBank=false);
    void chooseBank(R);
    void drawSong(R);
    void refreshSongs();
    File songFile;
    Array<File> songs;
    Item songBank;
    std::shared_ptr<const MidiSong> sequence;
    struct TrackRow {
        String title,caption;
        int volume=100;
        bool muted=false;
        int instrument=-1;
        float gain()const {return muted?0.f:volume*.01f;}
    };
    std::vector<TrackRow> trackRows;
    TrackRow clickRow;
    struct VoiceGroup {String title;bool drums;std::vector<int> keys;};
    std::vector<VoiceGroup> voiceGroups;
    std::map<int,String> voiceNames;
    int voiceTrack=-1,voiceGroup=0,voicePage=0;
    void indexInstruments(const Engine&);
    void openInstruments(int);
    void chooseInstrument(int,int);
    void drawInstruments(R);
    void drawSongMixer(R);
    String voiceLabel(int) const;
    double songSpeed=1;
    TrackRow& mixerRow(int i){return i<0?clickRow:trackRows[i];}
    void changeSongBpm(int);
    void chooseSongBpm(R);
    int mixPage=0;
    bool mixDirty=false;
    void readTrackMix();
    void saveTrackMix();
    void applyTrack(int);
    R songTrack;
    double scrub=-1;
    int scrubFinger=-1;
    bool songBusy=false;
    SongStatus playback;
    void drawDeck(R);
    void drawPads(R);
    void drawTransport(R);
    void drawLoop(R);
    void drawKeyboard(R);
    void drawPlay(R);
    void drawLibrary(R);
    void drawMix(R);
    void drawPorts(R);
    void drawAbout(R);
    void level(R,int,String,bool);
    void label(R,String,float,Colour,bool bold=false,int just=Justification::centredLeft);
    void box(R,Colour,float radius=10);
    void line(R,Colour);
    void tap(R,Fn,std::function<void(float)> drag={});
    void btn(R,String,Fn,int look=0,float fs=16);
    void menuBtn(R,String,Fn,int look=0);
    int noteAt(Point<int>);
    void clearFingers();
    bool isHot(R r) const{return r.contains(mouseX,mouseY);}
    bool saving=true;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(Studio)
};
}
