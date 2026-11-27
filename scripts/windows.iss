; Windows installer. Built by the native-builds workflow: ISCC -DVersion=x.y.z -DArt=<build_plugin.ps1 -Out> scripts\windows.iss
[Setup]
AppId=com.opengrid.dualsone
AppName=DualSone
AppVersion={#Version}
AppPublisher=OpenGrid
AppPublisherURL=https://opengrid.studio
AppCopyright=Copyright (c) 2026 Marcos Quirino Deida
DefaultDirName={commonpf}\OpenGrid\DualSone
DisableDirPage=yes
DisableProgramGroupPage=yes
LicenseFile=..\BINARY_LICENSE.txt
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0
PrivilegesRequired=admin
Compression=lzma2
SolidCompression=yes
OutputDir=..\dist
OutputBaseFilename=DualSone-{#Version}-windows-x64-setup
[Types]
Name: "full"; Description: "All formats"
Name: "custom"; Description: "Choose formats"; Flags: iscustom
[Components]
Name: "vst3"; Description: "VST3"; Types: full custom
Name: "clap"; Description: "CLAP"; Types: full custom
Name: "lv2"; Description: "LV2"; Types: full custom
[Files]
Source: "{#Art}\DualSone.vst3\*"; DestDir: "{commoncf}\VST3\DualSone.vst3"; Flags: recursesubdirs ignoreversion; Components: vst3
Source: "{#Art}\DualSone.clap"; DestDir: "{commoncf}\CLAP"; Flags: ignoreversion; Components: clap
Source: "{#Art}\DualSone.lv2\*"; DestDir: "{commoncf}\LV2\DualSone.lv2"; Flags: recursesubdirs ignoreversion; Components: lv2
Source: "..\LICENSE"; DestDir: "{app}"
Source: "..\BINARY_LICENSE.txt"; DestDir: "{app}"
Source: "..\THIRD_PARTY_LICENSES.md"; DestDir: "{app}"
Source: "..\README.md"; DestDir: "{app}"
Source: "..\CHANGELOG.md"; DestDir: "{app}"
Source: "..\RELEASE_NOTES.md"; DestDir: "{app}"
Source: "..\Licenses\*"; DestDir: "{app}\Licenses"
