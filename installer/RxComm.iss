[Setup]
AppPublisher=cKulo
AppPublisherURL=https://github.com/cKulo/rxcomm
AppSupportURL=https://github.com/cKulo/rxcommn/issues
AppName=RxComm for ooRexx
AppVersion=1.5
DefaultDirName={code:GetOORexxDir}
DefaultGroupName=RxComm
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
OutputDir=..\dist
OutputBaseFilename=RxComm-1.5-x64-Setup
Compression=lzma
SolidCompression=yes
DirExistsWarning=no

[Files]
Source: "..\build\RxComm.dll"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\docs\RxComm.chm"; DestDir: "{app}\doc"; Flags: ignoreversion
Source: "..\samples\*"; DestDir: "{app}\samples\rxcomm"; Flags: ignoreversion recursesubdirs

[Icons]
Name: "{group}\RxComm Dokumentation"; Filename: "{app}\doc\RxComm.chm"
Name: "{group}\RxComm Deinstallieren"; Filename: "{uninstallexe}"

[Code]
var
  DetectedOORexxDir: String;

function FindOORexxInstallDir(): String;
var
  InstallDir: String;
begin
  Result := '';

  // 1. Prüfung über Umgebungsvariable REXX_HOME
  InstallDir := GetEnv('REXX_HOME');
  if (InstallDir <> '') and FileExists(AddBackslash(InstallDir) + 'rexx.exe') then
  begin
    Result := InstallDir;
    exit;
  end;

  // 2. Prüfung über die 64-Bit Windows-Registry
  if RegQueryStringValue(HKLM64, 'SOFTWARE\ooRexx', 'InstallDir', InstallDir) and
     FileExists(AddBackslash(InstallDir) + 'rexx.exe') then
  begin
    Result := InstallDir;
    exit;
  end;

  // 3. Prüfung im Standard-Installationsverzeichnis
  InstallDir := ExpandConstant('{autopf}\ooRexx');
  if FileExists(AddBackslash(InstallDir) + 'rexx.exe') then
  begin
    Result := InstallDir;
    exit;
  end;
end;

function InitializeSetup(): Boolean;
begin
  DetectedOORexxDir := FindOORexxInstallDir();

  if DetectedOORexxDir = '' then
  begin
    Result := MsgBox(
      'Auf diesem System wurde keine bestehende ooRexx-Installation (rexx.exe) gefunden.' + #13#10 + #13#10 +
      'RxComm 1.5 benötigt Open Object Rexx (ooRexx 5.2+ x64), um zu funktionieren.' + #13#10 +
      'Möchten Sie die Installation trotzdem fortsetzen und das Zielverzeichnis manuell wählen?',
      mbConfirmation, MB_YESNO
    ) = IDYES;
  end
  else
  begin
    Result := True;
  end;
end;

function GetOORexxDir(Param: String): String;
begin
  if DetectedOORexxDir <> '' then
    Result := DetectedOORexxDir
  else
    Result := ExpandConstant('{autopf}\ooRexx');
end;
