# Identity: JUCE 1.1.1 release vs the port (openplugin-port scan, 2026-11-27, final build)

## VST3: 20 vs 20 parameters, 9 differences
- ids.class_flags: 0 -> 1
- ids.sdk_version: 'VST 3.8.0' -> 'VST 3.8.1'
- ids.sub_categories: 'Fx|Fx Dynamics' -> 'Fx|Dynamics'
- parameters only in 1.1.1: ['Bypass']
- parameters only in the port: ['Bypass']
- Detector text at 0/.25/.5/.75/1: ['LUFS (K)', 'LUFS (K)', 'LUFS (K)', 'RMS (flat)', 'RMS (flat)'] -> ['LUFS (K)', 'LUFS (K)', 'RMS (flat)', 'RMS (flat)', 'RMS (flat)']
- Mode.max: 1.0 -> 3.0
- Slow Window.max: 1.0 -> 2.0
- Slow Window text at 0/.25/.5/.75/1: ['200 ms', '200 ms', '400 ms', '3 s', '3 s'] -> ['200 ms', '400 ms', '400 ms', '3 s', '3 s']

## AU: 19 vs 19 parameters, 1 differences
- ids.factory_function: 'DualSoneAUFactory' -> 'OpenPluginAUFactory'

## CLAP: 19 vs 19 parameters, 2 differences
- Detector text at 0/.25/.5/.75/1: ['LUFS (K)', 'LUFS (K)', 'LUFS (K)', 'RMS (flat)', 'RMS (flat)'] -> ['LUFS (K)', 'LUFS (K)', 'RMS (flat)', 'RMS (flat)', 'RMS (flat)']
- Slow Window text at 0/.25/.5/.75/1: ['200 ms', '200 ms', '400 ms', '3 s', '3 s'] -> ['200 ms', '400 ms', '400 ms', '3 s', '3 s']

## AAX: 0 vs 0 parameters, 4 differences
- ids.found_in: None -> 'page-table'
- ids.manufacturer: None -> 'OpGr'
- ids.plugin_ids: None -> ['jcbb', 'jccc']
- ids.product: None -> 'Dsne'

