#include "platform/macos/navigation_sidebar_macos.h"

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <string_view>

namespace
{

void Require(const bool condition, const std::string_view message)
{
    if (!condition)
    {
        std::cerr << "FAIL: " << message << '\n';
        std::exit(1);
    }
}

void RequireSidebarWidth(NSSplitView* splitView, NSView* sidebar, const CGFloat width)
{
    OPANavigationSidebarAnimator* animator =
        [[OPANavigationSidebarAnimator alloc] init];
    [animator setWidth:width forSplitView:splitView animated:NO];
    Require(std::abs(NSWidth(sidebar.frame) - width) < 0.5,
            "Navigation Sidebar must occupy the requested width");
}

void PumpRunLoopFor(const NSTimeInterval duration)
{
    NSDate* deadline = [NSDate dateWithTimeIntervalSinceNow:duration];
    while ([deadline timeIntervalSinceNow] > 0)
    {
        [NSRunLoop.currentRunLoop runMode:NSDefaultRunLoopMode beforeDate:deadline];
    }
}

void TestNavigationSidebarUsesDividerPosition()
{
    [NSApplication sharedApplication];
    NSWindow* window = [[NSWindow alloc] initWithContentRect:NSMakeRect(0, 0, 960, 600)
                                                   styleMask:NSWindowStyleMaskTitled
                                                     backing:NSBackingStoreBuffered
                                                       defer:NO];
    NSSplitView* splitView = [[NSSplitView alloc] initWithFrame:NSZeroRect];
    splitView.translatesAutoresizingMaskIntoConstraints = NO;
    splitView.vertical = YES;
    splitView.dividerStyle = NSSplitViewDividerStyleThin;

    NSView* sidebar = [[NSView alloc] initWithFrame:NSZeroRect];
    sidebar.translatesAutoresizingMaskIntoConstraints = NO;
    NSView* content = [[NSView alloc] initWithFrame:NSZeroRect];
    content.translatesAutoresizingMaskIntoConstraints = NO;
    [splitView addArrangedSubview:sidebar];
    [splitView addArrangedSubview:content];
    [window.contentView addSubview:splitView];
    [NSLayoutConstraint activateConstraints:@[
        [splitView.leadingAnchor
            constraintEqualToAnchor:window.contentView.leadingAnchor],
        [splitView.trailingAnchor
            constraintEqualToAnchor:window.contentView.trailingAnchor],
        [splitView.topAnchor constraintEqualToAnchor:window.contentView.topAnchor],
        [splitView.bottomAnchor
            constraintEqualToAnchor:window.contentView.bottomAnchor],
    ]];
    [window.contentView layoutSubtreeIfNeeded];
    RequireSidebarWidth(splitView, sidebar, 64);
    RequireSidebarWidth(splitView, sidebar, 216);
    RequireSidebarWidth(splitView, sidebar, 240);
    RequireSidebarWidth(splitView, sidebar, 275);

    OPANavigationSidebarAnimator* animator =
        [[OPANavigationSidebarAnimator alloc] init];
    [animator setWidth:216 forSplitView:splitView animated:NO];
    [animator setWidth:64 forSplitView:splitView animated:YES];
    PumpRunLoopFor(0.08);
    const CGFloat intermediateWidth = NSWidth(sidebar.frame);
    PumpRunLoopFor(0.52);
    const CGFloat finalWidth = NSWidth(sidebar.frame);
    Require(
        intermediateWidth > 64.5 && intermediateWidth < 215.5,
        "animated Navigation Sidebar resizing must pass through an intermediate width");
    Require(std::abs(finalWidth - 64) < 0.5,
            "animated Navigation Sidebar resizing must reach its target width");

    [animator setWidth:216 forSplitView:splitView animated:NO];
    [animator setWidth:64 forSplitView:splitView animated:YES];
    PumpRunLoopFor(0.08);
    const CGFloat widthBeforeReversal = NSWidth(sidebar.frame);
    [animator setWidth:216 forSplitView:splitView animated:YES];
    Require(std::abs(NSWidth(sidebar.frame) - widthBeforeReversal) < 0.5,
            "reversing Navigation Sidebar animation must start from its live width");
    PumpRunLoopFor(0.60);
    Require(std::abs(NSWidth(sidebar.frame) - 216) < 0.5,
            "reversed Navigation Sidebar animation must reach its new target");
}

} // namespace

int main()
{
    @autoreleasepool
    {
        TestNavigationSidebarUsesDividerPosition();
    }
    return 0;
}
