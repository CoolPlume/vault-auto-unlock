#include "platform/macos/navigation_sidebar_macos.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace
{

constexpr NSTimeInterval kFrameInterval = 1.0 / 120.0;
constexpr NSTimeInterval kMaximumElapsedTime = 0.10;
constexpr CGFloat kResponse = 0.30;
constexpr CGFloat kDampingRatio = 1.0;
constexpr CGFloat kPositionTolerance = 0.25;
constexpr CGFloat kVelocityTolerance = 2.0;

} // namespace

@interface OPANavigationSidebarAnimator ()

@property(nonatomic, weak) NSSplitView* splitView;
@property(nonatomic, strong) NSTimer* timer;
@property(nonatomic) CGFloat position;
@property(nonatomic) CGFloat targetWidth;
@property(nonatomic) CGFloat velocity;
@property(nonatomic) NSTimeInterval lastTimestamp;

- (void)advanceAnimation;

@end

@implementation OPANavigationSidebarAnimator

- (BOOL)isAnimating
{
    return self.timer != nil;
}

- (void)setWidth:(const CGFloat)width
    forSplitView:(NSSplitView*)splitView
        animated:(const BOOL)animated
{
    if (splitView == nil || splitView.subviews.count < 2)
    {
        [self stopAnimation];
        return;
    }

    const CGFloat currentWidth = NSWidth(splitView.subviews.firstObject.frame);
    if (!animated || std::abs(currentWidth - width) < kPositionTolerance)
    {
        [self stopAnimation];
        [splitView setPosition:width ofDividerAtIndex:0];
        return;
    }

    const BOOL continuing = self.timer != nil && self.splitView == splitView;
    if (!continuing)
    {
        [self stopAnimation];
        self.velocity = 0;
    }
    self.splitView = splitView;
    self.position = currentWidth;
    self.targetWidth = width;
    self.lastTimestamp = NSProcessInfo.processInfo.systemUptime;

    if (self.timer != nil)
    {
        return;
    }

    __weak OPANavigationSidebarAnimator* weakSelf = self;
    NSTimer* timer =
        [NSTimer timerWithTimeInterval:kFrameInterval
                               repeats:YES
                                 block:^(NSTimer* source) {
                                   OPANavigationSidebarAnimator* strongSelf = weakSelf;
                                   if (strongSelf == nil)
                                   {
                                       [source invalidate];
                                       return;
                                   }
                                   [strongSelf advanceAnimation];
                                 }];
    timer.tolerance = kFrameInterval / 2;
    self.timer = timer;
    [NSRunLoop.mainRunLoop addTimer:timer forMode:NSRunLoopCommonModes];
}

- (void)advanceAnimation
{
    NSSplitView* splitView = self.splitView;
    if (splitView == nil || splitView.subviews.count < 2)
    {
        [self stopAnimation];
        return;
    }

    const NSTimeInterval now = NSProcessInfo.processInfo.systemUptime;
    NSTimeInterval remaining =
        std::clamp(now - self.lastTimestamp, 0.0, kMaximumElapsedTime);
    self.lastTimestamp = now;

    const CGFloat angularFrequency = 2 * std::numbers::pi_v<CGFloat> / kResponse;
    while (remaining > 0)
    {
        const NSTimeInterval step = std::min(remaining, kFrameInterval);
        const CGFloat displacement = self.position - self.targetWidth;
        const CGFloat acceleration =
            -2 * kDampingRatio * angularFrequency * self.velocity -
            angularFrequency * angularFrequency * displacement;
        const CGFloat distanceBefore = self.targetWidth - self.position;
        self.velocity += acceleration * step;
        self.position += self.velocity * step;
        remaining -= step;

        const CGFloat distanceAfter = self.targetWidth - self.position;
        if (distanceBefore * distanceAfter <= 0)
        {
            self.position = self.targetWidth;
            self.velocity = 0;
            break;
        }
    }

    const BOOL settled =
        std::abs(self.targetWidth - self.position) < kPositionTolerance &&
        std::abs(self.velocity) < kVelocityTolerance;
    if (settled)
    {
        self.position = self.targetWidth;
    }
    [splitView setPosition:self.position ofDividerAtIndex:0];

    if (settled)
    {
        [self stopAnimation];
    }
}

- (void)stopAnimation
{
    [self.timer invalidate];
    self.timer = nil;
    self.splitView = nil;
    self.velocity = 0;
    self.lastTimestamp = 0;
}

- (void)dealloc
{
    [self.timer invalidate];
}

@end
