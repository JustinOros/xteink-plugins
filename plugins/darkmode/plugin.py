import sys
import os

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
from framework.manifest import (
    PluginManifest, SourceFile, Include, SettingsField, PluginsTabEntry, ToggleHook, MainHook,
)


def get_manifest(ctx):
    return PluginManifest(
        name="darkmode",
        pretty_name="Dark Mode",
        source_files=[
            SourceFile("DarkModePlugin.h", "src/activities/settings"),
            SourceFile("DarkModePlugin.cpp", "src/activities/settings"),
        ],
        includes=[
            Include("activities/settings/DarkModePlugin.h", "cross_point_settings_h"),
        ],
        settings_fields=[
            SettingsField("uint8_t darkModeState = 0;"),
        ],
        plugins_tab_entries=[
            PluginsTabEntry(
                label="Dark Mode",
                kind="enum",
                key="darkModeState",
                option_labels=["Disabled", "Enabled"],
                value_text_expr="DarkModePlugin::stateName(static_cast<DarkModeState>(value))",
            ),
        ],
        toggle_hooks=[
            ToggleHook(key="darkModeState", code="    SETTINGS.screenInverted = SETTINGS.darkModeState ? 1 : 0;"),
        ],
        main_hooks=[
            MainHook(point="early_boot", code="  SETTINGS.darkModeState = SETTINGS.screenInverted ? 1 : 0;"),
        ],
    )
