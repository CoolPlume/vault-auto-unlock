#include "platform/macos/resident_surface_macos.h"

#import <AppKit/AppKit.h>

#include <iostream>
#include <memory>
#include <type_traits>
#include <utility>

namespace
{

bool Expect(const bool condition, const char* message)
{
    if (!condition)
    {
        std::cerr << "FAIL: " << message << '\n';
    }
    return condition;
}

opa::macos::ResidentSurfaceActions ActionsWithRefresh(int& refreshCount)
{
    opa::macos::ResidentSurfaceActions actions;
    actions.refresh = [&refreshCount] { ++refreshCount; };
    actions.openManagementWindow = [] {};
    actions.unlockNow = [] {};
    actions.directQuit = [] {};
    return actions;
}

bool TestVisibilityAndMoveOwnership()
{
    int firstRefreshCount = 0;
    opa::macos::MacResidentSurface first(ActionsWithRefresh(firstRefreshCount));
    bool ok = Expect(!first.visible(), "surface starts hidden");

    first.update({true, "before_show"});
    first.show();
    ok = Expect(first.visible(), "show makes the surface visible") && ok;
    ok =
        Expect(firstRefreshCount == 1, "show refreshes the initial presentation") && ok;

    first.show();
    ok = Expect(firstRefreshCount == 1, "show is idempotent while visible") && ok;
    first.update({false, "unlock_success"});

    opa::macos::MacResidentSurface moved(std::move(first));
    ok = Expect(!first.visible(), "move leaves the source hidden") && ok;
    ok = Expect(moved.visible(), "move transfers the visible surface") && ok;

    int replacementRefreshCount = 0;
    opa::macos::MacResidentSurface replacement(
        ActionsWithRefresh(replacementRefreshCount));
    replacement.show();
    ok = Expect(replacementRefreshCount == 1,
                "replacement surface is independently visible") &&
         ok;

    replacement = std::move(moved);
    ok = Expect(!moved.visible(), "move assignment clears its source") && ok;
    ok = Expect(replacement.visible(),
                "move assignment transfers the source status item") &&
         ok;

    replacement.hide();
    ok = Expect(!replacement.visible(), "hide removes the status item") && ok;
    replacement.hide();
    return ok;
}

bool TestRefreshMayDestroySurface()
{
    std::unique_ptr<opa::macos::MacResidentSurface> surface;
    opa::macos::ResidentSurfaceActions actions;
    actions.refresh = [&surface] { surface.reset(); };
    surface = std::make_unique<opa::macos::MacResidentSurface>(std::move(actions));
    surface->show();
    return Expect(surface == nullptr,
                  "refresh may destroy the surface without invalidating the callback");
}

} // namespace

int main()
{
    static_assert(!std::is_copy_constructible_v<opa::macos::MacResidentSurface>);
    static_assert(!std::is_copy_assignable_v<opa::macos::MacResidentSurface>);
    static_assert(std::is_nothrow_move_constructible_v<opa::macos::MacResidentSurface>);
    static_assert(std::is_nothrow_move_assignable_v<opa::macos::MacResidentSurface>);

    @autoreleasepool
    {
        [NSApplication sharedApplication];
        static_cast<void>(
            [NSApp setActivationPolicy:NSApplicationActivationPolicyAccessory]);
        if (!TestVisibilityAndMoveOwnership() || !TestRefreshMayDestroySurface())
        {
            return 1;
        }
    }
    std::cout << "All macOS Resident Surface tests passed.\n";
    return 0;
}
