#!/usr/bin/env python3

import json
import re
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
CATALOG = ROOT / "app/macos/SwiftUI/Localizable.xcstrings"
SWIFT_SOURCE = ROOT / "app/macos/SwiftUI/OnePasswordAutoUnlockApp.swift"
OBJC_SOURCES = (
    ROOT / "app/macos/SwiftUI/OPALocalization.h",
    ROOT / "app/macos/SwiftUI/OPAFrontendBridge.mm",
    ROOT / "app/macos/SwiftUI/swiftui_application_macos.mm",
    ROOT / "platform/macos/resident_surface_macos.mm",
    ROOT / "platform/macos/application_macos.mm",
    ROOT / "platform/macos/macos_compatibility.mm",
)

OPA_LOCALIZED = re.compile(
    r'OPA_LOCALIZED\(\s*@"((?:\\.|[^"\\])*)"\s*\)', re.DOTALL
)
SWIFT_LITERAL = re.compile(r'"((?:\\.|[^"\\])*)"')
CJK = re.compile(r"[\u3400-\u9fff]")


def swift_keys() -> set[str]:
    source = SWIFT_SOURCE.read_text(encoding="utf-8")
    keys = {value for value in SWIFT_LITERAL.findall(source) if CJK.search(value)}
    interpolated = {value for value in keys if r"\(" in value}
    if interpolated != {
        r"\(model.loginDelaySeconds) 秒",
        r"\(model.unlockTimeoutSeconds) 秒",
    }:
        raise AssertionError(
            "Update the localization contract for changed Swift interpolation keys: "
            f"{sorted(interpolated)}"
        )
    keys.difference_update(interpolated)
    keys.add("%lld 秒")
    keys.update({"1Password", "Vault Auto Unlock"})
    return keys


def objc_keys() -> set[str]:
    keys: set[str] = set()
    unlocalized: list[str] = []
    for path in OBJC_SOURCES:
        source = path.read_text(encoding="utf-8")
        keys.update(OPA_LOCALIZED.findall(source))
        without_localized_calls = OPA_LOCALIZED.sub("", source)
        for value in re.findall(r'@"((?:\\.|[^"\\])*)"', without_localized_calls):
            if CJK.search(value):
                unlocalized.append(f"{path.relative_to(ROOT)}: {value}")
    if unlocalized:
        raise AssertionError(
            "User-visible Objective-C++ strings must use OPA_LOCALIZED: "
            + "; ".join(sorted(unlocalized))
        )
    return keys


def assert_no_english_localization(value: object) -> None:
    if isinstance(value, dict):
        if "en" in value:
            raise AssertionError("Catalog must not contain a partial English localization")
        for child in value.values():
            assert_no_english_localization(child)
    elif isinstance(value, list):
        for child in value:
            assert_no_english_localization(child)


def main() -> None:
    catalog = json.loads(CATALOG.read_text(encoding="utf-8"))
    if catalog.get("sourceLanguage") != "zh-Hans":
        raise AssertionError("Catalog sourceLanguage must be exactly zh-Hans")
    assert_no_english_localization(catalog)

    expected = swift_keys() | objc_keys()
    actual = set(catalog.get("strings", {}))
    missing = sorted(expected - actual)
    stale = sorted(actual - expected)
    if missing or stale:
        details = []
        if missing:
            details.append(f"missing keys: {missing}")
        if stale:
            details.append(f"stale keys: {stale}")
        raise AssertionError("Localization Catalog differs from release sources; " + "; ".join(details))

    print(f"macOS localization catalog contract passed ({len(actual)} keys).")


if __name__ == "__main__":
    main()
