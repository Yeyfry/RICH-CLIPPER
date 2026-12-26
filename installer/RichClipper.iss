; Instalador de Windows de RICH CLIPPER (Inno Setup 6).
; Lo compila GitHub Actions:  ISCC /DAppVersion=1.0.0 /DVst3Dir=<ruta al .vst3> installer\RichClipper.iss

#ifndef AppVersion
  #define AppVersion "1.0.0"
#endif
#ifndef Vst3Dir
  #define Vst3Dir "..\build\RichClipper_artefacts\Release\VST3\RICH CLIPPER.vst3"
#endif

[Setup]
; No cambies AppId: es lo que permite actualizar encima y desinstalar.
AppId={{2D9B41F7-86C3-4B0E-A5D2-91E37C6A48F0}
AppName=RICH CLIPPER
AppVersion={#AppVersion}
AppVerName=RICH CLIPPER {#AppVersion} (VST3)
AppPublisher=The Headquarters
VersionInfoVersion={#AppVersion}
VersionInfoDescription=Instalador de RICH CLIPPER VST3
DefaultDirName={commoncf64}\VST3\RICH CLIPPER.vst3
; La carpeta estándar de VST3 es fija: todos los DAW la revisan, así que no se pregunta.
DisableWelcomePage=no
DisableDirPage=yes
DisableProgramGroupPage=yes
DisableReadyPage=yes
DirExistsWarning=no
UsePreviousAppDir=no
CreateAppDir=yes
UninstallFilesDir={commonpf64}\RICH CLIPPER
UninstallDisplayName=RICH CLIPPER (VST3)
UninstallDisplayIcon={commonpf64}\RICH CLIPPER\rich-clipper.ico
PrivilegesRequired=admin
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0
; Si un DAW tiene el plugin abierto, ofrece cerrarlo antes de copiar.
CloseApplications=yes
CloseApplicationsFilter=*.vst3,*.dll,*.exe
RestartApplications=no
Compression=lzma2/max
SolidCompression=yes
WizardStyle=modern
SetupIconFile=rich-clipper.ico
WizardImageFile=wizard-side.bmp
WizardSmallImageFile=wizard-small.bmp
OutputDir=..\dist-installer
OutputBaseFilename=RICH-CLIPPER-Instalador-Windows

[Languages]
Name: "es"; MessagesFile: "compiler:Languages\Spanish.isl"
Name: "en"; MessagesFile: "compiler:Default.isl"

[Messages]
es.FinishedLabelNoIcons=RICH CLIPPER ya está instalado.%n%nAbre tu DAW y vuelve a escanear los plugins. En FL Studio: Options > Manage plugins > Find installed plugins.
en.FinishedLabelNoIcons=RICH CLIPPER is installed.%n%nOpen your DAW and rescan plugins. In FL Studio: Options > Manage plugins > Find installed plugins.

[InstallDelete]
; Limpia una versión anterior para no mezclar archivos.
Type: filesandordirs; Name: "{app}\Contents"

[Files]
Source: "{#Vst3Dir}\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "rich-clipper.ico"; DestDir: "{commonpf64}\RICH CLIPPER"; Flags: ignoreversion

[UninstallDelete]
Type: dirifempty; Name: "{app}"
Type: dirifempty; Name: "{commonpf64}\RICH CLIPPER"
