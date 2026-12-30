[Setup]
AppId={{7C0B6A52-3E0D-4B7E-9A55-1F5D20C4E8B1}
AppName=HiFi Cabinets
AppVersion=1.0.0
AppPublisher=Nostalgic Plugins
DefaultDirName={commoncf64}\VST3
DisableDirPage=yes
DisableProgramGroupPage=yes
UninstallFilesDir={autopf}\Nostalgic Plugins\HiFi Cabinets
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0
PrivilegesRequired=admin
OutputDir=salida
OutputBaseFilename=HiFi-Cabinets-Instalador
Compression=lzma2
SolidCompression=yes
WizardStyle=modern

[Languages]
Name: "es"; MessagesFile: "compiler:Languages\Spanish.isl"

[InstallDelete]
Type: filesandordirs; Name: "{commoncf64}\VST3\HiFi Cabinets.vst3"

[Files]
Source: "..\build\HiFiCabinets_artefacts\Release\VST3\HiFi Cabinets.vst3\*"; DestDir: "{commoncf64}\VST3\HiFi Cabinets.vst3"; Flags: recursesubdirs ignoreversion
