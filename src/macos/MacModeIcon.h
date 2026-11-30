#pragma once

#import <Cocoa/Cocoa.h>

NS_ASSUME_NONNULL_BEGIN

namespace zzhuyin::macos {

// Renders a crisp HiDPI (16x16 pt) framed keycap mode icon matching Windows LangBarButton:
// - Traditional Chinese: Deep Teal / Ice-Ivory "ㄅ"
// - Simplified Chinese:  Warm Terracotta / Cream "简"
// - English:             Cool Slate "英"
// Optional contrasting dot at bottom-right when full_shape is active.
NSImage* RenderModeIcon(bool is_native, bool is_full_shape, bool is_simplified);

} // namespace zzhuyin::macos

NS_ASSUME_NONNULL_END
