#include "pch.h"
#include "App.xaml.h"
#include "MainWindow.xaml.h"

using namespace winrt::Microsoft::UI::Xaml;

namespace winrt::WinUIArchitectureSpike::implementation
{

App::App()
{
#if defined(_DEBUG) && !defined(DISABLE_XAML_GENERATED_BREAK_ON_UNHANDLED_EXCEPTION)
    UnhandledException([](IInspectable const&, UnhandledExceptionEventArgs const& event)
    {
        if (IsDebuggerPresent())
        {
            const auto message = event.Message();
            static_cast<void>(message);
            __debugbreak();
        }
    });
#endif
}

void App::OnLaunched(LaunchActivatedEventArgs const&)
{
    window_ = make<MainWindow>();
    window_.Activate();
}

} // namespace winrt::WinUIArchitectureSpike::implementation
