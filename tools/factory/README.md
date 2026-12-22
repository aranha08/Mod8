# Factory presets

Mod8's factory content is generated, checked and then built into the plugin.

```bash
build-plugin/plugin/mod8_plugin_tests_artefacts/Release/mod8_plugin_tests --dump-layout /tmp/layout.json
python3 tools/factory/make_factory.py /tmp/layout.json plugin/resources/factory
cmake --build build-plugin
build-plugin/plugin/mod8_plugin_tests_artefacts/Release/mod8_plugin_tests --audit-factory docs/factory-audit.md
```

- `presets_global.py`: the 100 global presets (categories, slots, Morph scenes, LFOs, routing).
- `presets_effects.py`: 5 presets per effect.
- `banks.py`: the 12 extra Rhythm / Slice pattern banks.
- `factory_core.py`: the preset format and the checks (every parameter, choice and range is checked
  against the layout dump; mistakes stop the script).
