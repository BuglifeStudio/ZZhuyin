#import <Carbon/Carbon.h>
#import <Cocoa/Cocoa.h>
#import <InputMethodKit/InputMethodKit.h>

#include <cstring>

static NSString* const kZZhuyinConnectionName = @"com.buglife.inputmethod.ZZhuyin_Connection";

static int RegisterInputSourceFromMainBundle(BOOL enableSource) {
    NSURL* bundleURL = [[NSBundle mainBundle] bundleURL];
    if (!bundleURL) {
        return 1;
    }

    OSStatus regStatus = TISRegisterInputSource((__bridge CFURLRef)bundleURL);
    if (regStatus != noErr) {
        NSLog(@"ZZhuyin: TISRegisterInputSource returned %d", static_cast<int>(regStatus));
    }

    if (enableSource) {
        NSString* rawId = [[NSBundle mainBundle] bundleIdentifier];
        NSString* bundleId = rawId ? rawId : @"com.buglife.inputmethod.ZZhuyin";
        NSDictionary* filter = @{ (__bridge NSString*)kTISPropertyBundleID: bundleId };
        CFArrayRef cfList = TISCreateInputSourceList((__bridge CFDictionaryRef)filter, true);
        if (cfList) {
            NSArray* sources = (__bridge_transfer NSArray*)cfList;
            for (id item in sources) {
                TISInputSourceRef src = (__bridge TISInputSourceRef)item;
                CFBooleanRef canEnable = static_cast<CFBooleanRef>(
                    TISGetInputSourceProperty(src, kTISPropertyInputSourceIsEnableCapable));
                if (canEnable == kCFBooleanTrue) {
                    TISEnableInputSource(src);
                }
            }
        }
    }

    return (regStatus == noErr) ? 0 : 1;
}

int main(int argc, const char* argv[]) {
    @autoreleasepool {
        for (int i = 1; i < argc; ++i) {
            if (std::strcmp(argv[i], "--register") == 0) {
                return RegisterInputSourceFromMainBundle(NO);
            }
            if (std::strcmp(argv[i], "--register-and-enable") == 0) {
                return RegisterInputSourceFromMainBundle(YES);
            }
        }

        [NSApplication sharedApplication];

        NSString* bundleId = [[NSBundle mainBundle] bundleIdentifier];
        if (!bundleId) {
            bundleId = @"com.buglife.inputmethod.ZZhuyin";
        }

        IMKServer* server = [[IMKServer alloc] initWithName:kZZhuyinConnectionName
                                           bundleIdentifier:bundleId];
        if (!server) {
            NSLog(@"ZZhuyin: Failed to initialize IMKServer for %@", bundleId);
            return 1;
        }

        [[NSApplication sharedApplication] run];
        (void)server;
    }
    return 0;
}
