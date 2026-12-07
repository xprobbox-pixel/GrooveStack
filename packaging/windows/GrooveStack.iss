#ifndef AppVersion
  #error AppVersion is required
#endif
#ifndef PluginDir
  #error PluginDir is required
#endif
#ifndef NoticesDir
  #error NoticesDir is required
#endif
#ifndef InstallerOutput
  #error InstallerOutput is required
#endif

[Setup]
AppId={{8A192B89-95E9-4C0E-819D-C79F05E77BBC}
AppName=GrooveStack VST3
AppVersion={#AppVersion}
AppPublisher=GrooveStack Audio
AppPublisherURL=https://github.com/xprobbox-pixel/GrooveStack
DefaultDirName={autopf}\GrooveStack Audio\GrooveStack
DisableDirPage=yes
DisableProgramGroupPage=yes
PrivilegesRequired=admin
ArchitecturesAllowed=x64os
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0
OutputDir={#InstallerOutput}
OutputBaseFilename=GrooveStack-{#AppVersion}-Windows-x64-Setup
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
DisableWelcomePage=no
CloseApplications=yes
CloseApplicationsFilter=*.exe,*.dll,*.vst3
RestartApplications=no
UninstallDisplayName=GrooveStack VST3
VersionInfoVersion={#AppVersion}
VersionInfoDescription=GrooveStack Windows x64 VST3 Installer
VersionInfoProductName=GrooveStack
VersionInfoProductVersion={#AppVersion}

[Messages]
WelcomeLabel1=Install GrooveStack VST3
WelcomeLabel2=This installs the Windows x64 VST3 plugin for all users in the standard system VST3 folder.%n%nQuit your DAW before continuing. Reopen it and rescan plugins after installation.%n%nThis is a development build. DAW compatibility qualification is still in progress.

[Files]
Source: "{#PluginDir}\*"; DestDir: "{commoncf64}\VST3\GrooveStack.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#NoticesDir}\*"; DestDir: "{app}\Notices"; Flags: ignoreversion
Source: "{#SourcePath}\README.txt"; DestDir: "{app}"; Flags: ignoreversion
