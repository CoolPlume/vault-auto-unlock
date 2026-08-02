# Use Platform-Native Adaptive Glass Materials

Status: accepted

Clarification: ADR-0037 superseded this decision's original prohibition on the Windows App SDK and its Direct2D/DWM-specific rendering choice. The adaptive design intent and every macOS clause remain in force.

The redesigned native interfaces will share an adaptive glass design language without sharing a rendering implementation. macOS 26 and later will adopt system Liquid Glass through standard AppKit components, while macOS 15 will preserve the same hierarchy with native visual-effect fallbacks. Windows 11 24H2 will use WinUI 3 system materials, controls, and accessible fallbacks. Neither platform will add screen capture, custom refraction shaders, global system hooks, or a third-party UI runtime merely to imitate the other platform's optical behavior.
