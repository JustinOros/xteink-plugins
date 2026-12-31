import sys
import os

PLUGIN_DIR = os.path.dirname(os.path.abspath(__file__))

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
from framework.manifest import (
    PluginManifest, SourceFile, Include, SettingActionEnumValue, PluginsTabEntry,
)


def _write_names(ctx):
    path = os.path.join(PLUGIN_DIR, "names.txt")
    text = ""
    if os.path.exists(path):
        with open(path, "r", encoding="utf-8") as f:
            text = f.read()
    escaped = text.replace("\\", "\\\\").replace('"', '\\"').replace("\r", "").replace("\n", "\\n")
    out = os.path.join(ctx.repo_dir, "src", "activities", "TheOrvilleNames.h")
    with open(out, "w", encoding="utf-8") as f:
        f.write("#pragma once\n\nnamespace orosville {\ninline const char* const EMBEDDED_NAMES = \"" + escaped + "\";\n}\n")


def get_manifest(ctx):
    return PluginManifest(
        name="theorosville",
        pretty_name="The Orville",
        source_files=[
            SourceFile("TheOrvilleGame.h", "src/activities"),
            SourceFile("TheOrvilleActivity.h", "src/activities"),
            SourceFile("TheOrvilleActivity.cpp", "src/activities"),
        ],
        includes=[
            Include("activities/TheOrvilleActivity.h", "settings_activity_cpp"),
        ],
        post_patch=_write_names,
        setting_actions=[
            SettingActionEnumValue("TheOrville"),
        ],
        plugins_tab_entries=[
            PluginsTabEntry(
                label="The Orville",
                kind="action",
                action_name="TheOrville",
                action_value_text="Launch",
                activity_launch_expr="std::make_unique<TheOrvilleActivity>(renderer, mappedInput)",
            ),
        ],
    )
