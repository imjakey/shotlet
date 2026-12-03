#pragma once
#import <AppKit/AppKit.h>
#include "i18n/Localization.h"

// 滚动采集使用原生透明视图，不依赖 SDL 的窗口背景或 Metal 合成。
@interface ShotletScrollMaskView : NSView
@property(nonatomic) NSRect selectionRect;
@property(nonatomic) BOOL reverseScrollBlocked;
// 采集失败原因；非空时以警告色替换常规提示，避免失败后界面无反馈。
@property(nonatomic, copy) NSString* failureMessage;
@property(nonatomic) shotlet::Language language;
@end
