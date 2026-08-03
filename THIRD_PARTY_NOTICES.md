# Third-Party Notices

Vault Auto Unlock does not bundle the 1Password desktop application and does
not contain 1Password or AgileBits artwork. Apple system frameworks used by the
macOS build are supplied by macOS and are not redistributed in the DMG.

The self-contained Windows build uses these Microsoft packages. Exact versions
are locked in `windows/packages.lock.json` and are also listed in the release
SPDX SBOM:

- [Windows App SDK](https://github.com/microsoft/WindowsAppSDK), MIT License;
- [C++/WinRT](https://github.com/microsoft/cppwinrt), MIT License;
- [Windows Implementation Libraries](https://github.com/microsoft/wil), MIT License;
- Microsoft Windows SDK Build Tools, under the license terms shipped with the
  corresponding NuGet package.

The Windows Setup is generated with
[Inno Setup](https://jrsoftware.org/isinfo.php). Its compiler is a build tool;
the generated installer includes Inno Setup runtime code under Inno Setup's
published license and notices. The repository also carries the upstream
user-contributed `ChineseSimplified.isl` translation resource; its upstream
header credits the translation maintainer and source, and those notices are
retained so the official build does not depend on a runner's optional language
installation.

The repository's own source is licensed under the MIT License in `LICENSE`.
Package-provided license files and the license texts at the linked upstream
projects remain authoritative for their respective components.
