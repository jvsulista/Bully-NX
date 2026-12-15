#!/usr/bin/env python3
"""Instrument the pinned SDK boot path without using the ReXGlue logger."""
import argparse
from pathlib import Path

POINTS = {
    "src/ui/windowed_app_main_switch.cpp": [
        ("  auto remaining = rex::cvar::Init(argc, argv);", "main entered"),
        ("  rex::cvar::ApplyEnvironment();", "cvar Init returned"),
        ("  rex::InitLoggingEarly();", "ApplyEnvironment returned"),
        ("  int result;", "InitLoggingEarly returned"),
        ("    if (!app_context.Initialize()) {", "context constructed"),
        ("    std::unique_ptr<rex::ui::WindowedApp> app = rex::ui::GetWindowedAppCreator()(app_context);", "context Initialize returned"),
        ("    const auto& option_names = app->GetPositionalOptions();", "app created"),
        ("    const bool initialized = app->OnInitialize();", "calling OnInitialize"),
        ("    if (!initialized) {", "OnInitialize returned"),
    ],
    "src/ui/rex_app.cpp": [
        ("  if (!SetupEnvironment())", "SetupEnvironment enter"),
        ("  if (!SetupPresentation())", "SetupEnvironment returned"),
        ("  auto paths = OnFinalizePaths(resolved_defaults_, MakeResumeCallback());", "SetupPresentation returned"),
        ("  if (!ConstructRuntime(*paths))", "ConstructRuntime enter"),
        ("  auto exe_dir = rex::filesystem::GetExecutableFolder();", "GetExecutableFolder enter"),
        ("  OnConfigurePaths(path_config);", "OnConfigurePaths enter"),
        ("  if (std::filesystem::exists(config_path_))\n    rex::cvar::LoadConfig(config_path_);", "config loading"),
        ("  std::string log_file_cvar = REXCVAR_GET(log_file);", "config loading returned"),
        ("  rex::InitLogging(log_config);", "InitLogging enter"),
        ("  rex::RegisterLogLevelCallback();", "InitLogging returned"),
    ],
}
def instrument(text, points):
    if "BULLY051 " in text:
        raise ValueError("already instrumented")
    text = "#include <cstdio>\n" + text
    for anchor, label in points:
        if text.count(anchor) != 1:
            raise ValueError("unexpected source anchor: " + anchor)
        indent = anchor[:len(anchor)-len(anchor.lstrip())]
        line = indent + 'std::fputs("BULLY051 ' + label + '\\n", stderr); std::fflush(stderr);\n'
        text = text.replace(anchor, line + anchor, 1)
    return text

def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("sdk", type=Path)
    args = p.parse_args()
    pending = {}
    for name, points in POINTS.items():
        path = args.sdk / name
        pending[path] = instrument(path.read_text(), points)
    for path, content in pending.items():
        path.write_text(content)
    print("Boot checkpoints added; rebuild required.")

if __name__ == "__main__":
    main()
