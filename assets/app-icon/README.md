# App Icon Sources

`app-icon.svg` is the canonical layered source. Its named groups separate the graphite background, local-device silhouette, and teal open automation loop. The dark, tinted, and high-contrast SVGs are platform appearance sources; blur, masks, reflections, and shadows remain the platform's responsibility.

Run `scripts/generate_app_icons.sh` on macOS to regenerate `platform/macos/resources/AppIcon.icns`, `platform/windows/resources/AppIcon.ico`, and the 1024-pixel inspection PNG. The SVG and generated PNG use sRGB. The ICO contains 16, 20, 24, 32, 40, 48, 64, and 256-pixel PNG representations.
