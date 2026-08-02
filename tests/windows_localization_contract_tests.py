#!/usr/bin/env python3

from __future__ import annotations

import re
import unittest
import xml.etree.ElementTree as ET
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
CPP_PATH = ROOT / "windows" / "app" / "MainWindow.xaml.cpp"
APP_CPP_PATH = ROOT / "windows" / "app" / "App.xaml.cpp"
PCH_PATH = ROOT / "windows" / "app" / "pch.h"
ENTRYPOINT_PATH = ROOT / "windows" / "app" / "main.cpp"
XAML_PATH = ROOT / "windows" / "app" / "MainWindow.xaml"
RESW_PATH = (
    ROOT / "windows" / "app" / "Strings" / "zh-Hans" / "Resources.resw"
)
PROJECT_PATH = ROOT / "windows" / "VaultAutoUnlock.vcxproj"
LAUNCH_ROUTING_SMOKE_PATH = ROOT / "tests" / "windows_launch_routing_smoke.ps1"
RESIDENT_LIFECYCLE_SMOKE_PATH = (
    ROOT / "tests" / "windows_resident_lifecycle_smoke.ps1"
)
WIN32_RESOURCE_PATH = ROOT / "platform" / "windows" / "app.rc"
WIN32_RESOURCE_HEADER_PATH = ROOT / "platform" / "windows" / "resources.h"
RESIDENT_SURFACE_PATH = ROOT / "platform" / "windows" / "resident_surface_windows.cpp"
COMPATIBILITY_PATH = ROOT / "platform" / "windows" / "windows_compatibility.cpp"
MSBUILD_NAMESPACE = {"msb": "http://schemas.microsoft.com/developer/msbuild/2003"}
XAML_NAMESPACE = "{http://schemas.microsoft.com/winfx/2006/xaml}"
LOCALIZABLE_PROPERTIES = {
    "AutomationProperties.Name",
    "Content",
    "Header",
    "Message",
    "OffContent",
    "OnContent",
    "PlaceholderText",
    "Text",
    "Title",
    "ToolTipService.ToolTip",
}


def resource_names() -> list[str]:
    root = ET.parse(RESW_PATH).getroot()
    return [entry.attrib["name"] for entry in root.findall("data")]


class WindowsLocalizationContractTests(unittest.TestCase):
    def test_pre_xaml_dialog_uses_simplified_chinese_win32_resources(self) -> None:
        entrypoint = ENTRYPOINT_PATH.read_text(encoding="utf-8")
        resource_header = WIN32_RESOURCE_HEADER_PATH.read_text(encoding="utf-8")
        win32_resources = WIN32_RESOURCE_PATH.read_text(encoding="utf-8")

        expected_ids = {
            "IDS_BOOTSTRAP_WINDOW_TITLE",
            "IDS_BOOTSTRAP_FAILURE_TITLE",
            "IDS_BOOTSTRAP_FAILURE_BODY",
        }
        definitions = {
            name: int(value)
            for name, value in re.findall(
                r"^#define\s+(IDS_BOOTSTRAP_[A-Z_]+)\s+(\d+)\s*$",
                resource_header,
                re.MULTILINE,
            )
        }
        self.assertEqual(set(definitions), expected_ids)
        self.assertEqual(len(set(definitions.values())), len(expected_ids))

        self.assertIn('#include "platform/windows/resources.h"', entrypoint)
        reporter = entrypoint[
            entrypoint.index("void ReportXamlBootstrapFailure") : entrypoint.index(
                "void RedirectActivationFromMta"
            )
        ]
        self.assertIn('opa::WriteStatus(L"fatal_Xaml");', reporter)
        self.assertEqual(
            set(re.findall(r"MAKEINTRESOURCEW\((IDS_BOOTSTRAP_[A-Z_]+)\)", reporter)),
            expected_ids,
        )
        self.assertNotIn('L"', reporter.replace('L"fatal_Xaml"', ""))

        for resource_id in expected_ids:
            self.assertRegex(
                entrypoint,
                rf"MAKEINTRESOURCEW\(\s*{resource_id}\s*\)",
            )
            self.assertRegex(
                win32_resources,
                rf"(?m)^\s*{resource_id}\s+(?:VAU_PRODUCT_NAME|\"[^\"]+\")\s*$",
            )

        self.assertIn("#pragma code_page(65001)", win32_resources)
        self.assertRegex(
            win32_resources,
            r"LANGUAGE\s+(?:LANG_CHINESE|0x04)\s*,\s*"
            r"(?:SUBLANG_CHINESE_SIMPLIFIED|0x02)",
        )
        self.assertNotRegex(entrypoint, r'L"(?:\\.|[^"\\])*[\u4e00-\u9fff]')

        project = ET.parse(PROJECT_PATH).getroot()
        compiled_resources = [
            item.attrib.get("Include", "").replace("/", "\\")
            for item in project.findall(".//msb:ResourceCompile", MSBUILD_NAMESPACE)
            if "Include" in item.attrib
        ]
        self.assertEqual(len(compiled_resources), 1)
        self.assertTrue(
            compiled_resources[0].endswith(r"platform\windows\app.rc"),
            compiled_resources,
        )

    def test_resident_surface_uses_win32_string_resources(self) -> None:
        source = RESIDENT_SURFACE_PATH.read_text(encoding="utf-8")
        resource_header = WIN32_RESOURCE_HEADER_PATH.read_text(encoding="utf-8")
        win32_resources = WIN32_RESOURCE_PATH.read_text(encoding="utf-8")
        expected_ids = {
            "IDS_RESIDENT_OPEN_MANAGEMENT",
            "IDS_RESIDENT_UNLOCK_NOW",
            "IDS_RESIDENT_LAST_RESULT_PREFIX",
            "IDS_RESIDENT_NO_LAST_RESULT",
            "IDS_RESIDENT_DIRECT_QUIT",
        }
        definitions = {
            name: int(value)
            for name, value in re.findall(
                r"^#define\s+(IDS_[A-Z_]+)\s+(\d+)\s*$",
                resource_header,
                re.MULTILINE,
            )
        }
        self.assertTrue(expected_ids <= set(definitions))
        self.assertEqual(len(definitions.values()), len(set(definitions.values())))
        for resource_id in expected_ids:
            self.assertIn(resource_id, source)
            self.assertRegex(
                win32_resources,
                rf'(?m)^\s*{resource_id}\s+"[^"]+"\s*$',
            )
        self.assertIn("LoadStringW", source)
        self.assertNotRegex(source, r'L"(?:\\.|[^"\\])*[\u4e00-\u9fff]')

    def test_platform_compatibility_messages_use_win32_resources(self) -> None:
        source = COMPATIBILITY_PATH.read_text(encoding="utf-8")
        resource_header = WIN32_RESOURCE_HEADER_PATH.read_text(encoding="utf-8")
        win32_resources = WIN32_RESOURCE_PATH.read_text(encoding="utf-8")
        expected_ids = {
            "IDS_COMPATIBILITY_ADVISORY_STDERR",
            "IDS_UNSUPPORTED_PLATFORM_STDERR",
            "IDS_UNSUPPORTED_PLATFORM_DIALOG_BODY",
            "IDS_UNSUPPORTED_PLATFORM_DIALOG_TITLE",
        }
        self.assertTrue(
            expected_ids <= set(re.findall(r"^#define\s+(IDS_[A-Z_]+)", resource_header, re.MULTILINE))
        )
        for resource_id in expected_ids:
            self.assertIn(resource_id, source)
            self.assertRegex(
                win32_resources,
                rf'(?m)^\s*{resource_id}\s+"[^"]+"\s*$',
            )
        self.assertIn("WideCharToMultiByte", source)
        self.assertNotRegex(source, r'"(?:\\.|[^"\\])*[\u4e00-\u9fff]')

    def test_cpp_resource_keys_exist(self) -> None:
        source = "\n".join(
            path.read_text(encoding="utf-8") for path in (CPP_PATH, APP_CPP_PATH)
        )
        referenced = set(
            re.findall(r'Resource(?:Text|String|Utf8)\(L"([^"]+)"', source)
        )
        missing = sorted(referenced - set(resource_names()))
        self.assertEqual(missing, [])

    def test_xaml_visible_literals_are_resource_bound(self) -> None:
        resources = set(resource_names())
        root = ET.parse(XAML_PATH).getroot()
        unbound: list[str] = []
        missing: list[str] = []

        for element in root.iter():
            uid = element.attrib.get(f"{XAML_NAMESPACE}Uid")
            for property_name, value in element.attrib.items():
                simple_name = property_name.rsplit("}", 1)[-1]
                if simple_name not in LOCALIZABLE_PROPERTIES:
                    continue
                if not uid:
                    if value and not value.startswith("{"):
                        unbound.append(
                            f"{element.tag.rsplit('}', 1)[-1]}.{simple_name}"
                        )
                    continue
                key = f"{uid}.{simple_name}"
                if key not in resources:
                    missing.append(key)

        self.assertEqual(sorted(unbound), [])
        self.assertEqual(sorted(missing), [])

    def test_window_title_is_assigned_through_the_resource_loader(self) -> None:
        root = ET.parse(XAML_PATH).getroot()
        self.assertEqual(root.tag.rsplit("}", 1)[-1], "Window")
        self.assertNotIn(f"{XAML_NAMESPACE}Uid", root.attrib)
        self.assertNotIn("Title", root.attrib)

        source = CPP_PATH.read_text(encoding="utf-8")
        self.assertIn('AppWindow().Title(ResourceText(L"Window.Title"));', source)
        self.assertIn("Window.Title", resource_names())

    def test_programmatic_resources_use_mrt_core_pri_paths(self) -> None:
        for path, helper_name in (
            (CPP_PATH, "ResourceText"),
            (APP_CPP_PATH, "ResourceUtf8"),
        ):
            source = path.read_text(encoding="utf-8")
            helper = re.search(
                rf"\[\[nodiscard\]\][^\n]+{helper_name}\([^)]*\)\s*"
                r"\{(?P<body>.*?)\n\}",
                source,
                re.DOTALL,
            )
            self.assertIsNotNone(helper, path)
            body = helper.group("body")
            self.assertIn(
                "winrt::Microsoft::Windows::ApplicationModel::Resources::",
                body,
            )
            self.assertRegex(
                body,
                r"std::replace\(resourceId\.begin\(\), resourceId\.end\(\), "
                r"L'\.', L'/'\);[\s\S]+\.GetString\(resourceId\)",
            )
            self.assertNotIn(
                "winrt::Windows::ApplicationModel::Resources::",
                body,
            )

        precompiled_header = PCH_PATH.read_text(encoding="utf-8")
        self.assertIn(
            "#include <winrt/Microsoft.Windows.ApplicationModel.Resources.h>",
            precompiled_header,
        )
        self.assertNotIn(
            "#include <winrt/Windows.ApplicationModel.Resources.h>",
            precompiled_header,
        )

    def test_runtime_smokes_expect_the_canonical_window_title(self) -> None:
        for path in (LAUNCH_ROUTING_SMOKE_PATH, RESIDENT_LIFECYCLE_SMOKE_PATH):
            source = path.read_text(encoding="utf-8-sig")
            self.assertIn("$windowTitle = 'Vault Auto Unlock'", source)

    def test_resource_keys_are_unique_and_nonempty(self) -> None:
        names = resource_names()
        self.assertEqual(len(names), len(set(names)))
        root = ET.parse(RESW_PATH).getroot()
        empty = sorted(
            entry.attrib["name"]
            for entry in root.findall("data")
            if entry.find("value") is None or entry.find("value").text is None
        )
        self.assertEqual(empty, [])

    def test_cpp_user_visible_chinese_is_not_hardcoded(self) -> None:
        source = "\n".join(
            path.read_text(encoding="utf-8") for path in (CPP_PATH, APP_CPP_PATH)
        )
        string_literals = re.findall(r'(?:u8|L)?"(?:\\.|[^"\\])*"', source)
        hardcoded = sorted(
            literal
            for literal in string_literals
            if re.search(r"[\u4e00-\u9fff]", literal)
        )
        self.assertEqual(hardcoded, [])

    def test_settings_diagnostics_do_not_bypass_the_resource_boundary(self) -> None:
        source = CPP_PATH.read_text(encoding="utf-8")
        self.assertNotIn("error.c_str()", source)
        self.assertNotIn("inspected.error", source)
        self.assertNotRegex(source, r"\.Message\(importError\)")


if __name__ == "__main__":
    unittest.main()
