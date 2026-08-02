#pragma once

#include "MainWindow.g.h"

namespace winrt::WinUIArchitectureSpike::implementation
{

struct MainWindow : MainWindowT<MainWindow>
{
    MainWindow() = default;
};

} // namespace winrt::WinUIArchitectureSpike::implementation

namespace winrt::WinUIArchitectureSpike::factory_implementation
{

struct MainWindow : MainWindowT<MainWindow, implementation::MainWindow>
{
};

} // namespace winrt::WinUIArchitectureSpike::factory_implementation
