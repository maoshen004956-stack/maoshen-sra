// SPDX-License-Identifier: AGPL-3.0-only
#include <juce_gui_extra/juce_gui_extra.h>
#import <AVKit/AVKit.h>
#import <AVFAudio/AVFAudio.h>

namespace jam {
// Use the system's own button and list. USB routing and the availability of
// wireless receivers are managed by iOS, not the JUCE audio device type.
std::unique_ptr<juce::Component> makeRoutePicker() {
    auto host=std::make_unique<juce::UIViewComponent>();
    AVRoutePickerView* picker=[[AVRoutePickerView alloc] initWithFrame:CGRectMake(0,0,44,44)];
    picker.tintColor=[UIColor colorWithRed:.09 green:.17 blue:.16 alpha:1];
    picker.activeTintColor=[UIColor colorWithRed:.94 green:.33 blue:.18 alpha:1];
    picker.accessibilityLabel=@"选择音频输出";
   #if __has_feature(objc_arc)
    host->setView((__bridge void*)picker);
   #else
    host->setView(picker);
    [picker release];
   #endif
    return host;
}
juce::String currentRouteName() {
    juce::StringArray names;
    for(AVAudioSessionPortDescription* port in [AVAudioSession sharedInstance].currentRoute.outputs)
        if(port.portName.length)names.add(juce::String::fromUTF8(port.portName.UTF8String));
    return names.joinIntoString(" / ");
}
}
