# Target Windows 11 24H2 and macOS 15

Clarification: ADR-0038 supersedes this decision's hard Windows minimum with a
Windows 11 25H2 validation baseline and a non-blocking advisory on earlier
versions. The macOS 15 minimum remains in force.

The application will target Windows 11 version 24H2 and macOS 15 as its minimum supported operating systems. Shared Core code remains portable C++23, while platform adapters and native Views may rely on APIs available at these minimum versions. Supporting Windows 10 or macOS 14 and earlier is outside the compatibility contract.

The Windows composition root will reject older Windows versions before initializing application services. GUI launches will show a native explanatory dialog, while CLI launches will return a stable unsupported-platform exit code. The macOS build will declare a deployment target of 15.0 and rely on the operating system to prevent launch on older releases.
