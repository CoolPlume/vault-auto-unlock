# Build the macOS View with Programmatic AppKit

The macOS Management Window and menu-bar shell will use programmatic AppKit implemented in Objective-C++ and built by the existing CMake project. The project will not add SwiftUI, storyboards, nibs, a separate Xcode project, or a separate helper executable, preserving one build graph, one application executable, and direct use of the C++ Application Core and Presentation Model while leaving signing and notarization as later bundle steps.
