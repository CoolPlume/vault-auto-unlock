#pragma once

#import <AppKit/AppKit.h>

@interface OPANavigationSidebarAnimator : NSObject

@property(nonatomic, readonly, getter=isAnimating) BOOL animating;

- (void)setWidth:(CGFloat)width
    forSplitView:(NSSplitView*)splitView
        animated:(BOOL)animated;
- (void)stopAnimation;

@end
