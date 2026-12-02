; Created by Gianluigi Antonelli.
;
; Free software for creative, educational and research purposes,
; developed for audio, cinema and multimedia applications.
;
; Distributed under the GNU Affero General Public License.
;
; Copyright (C) 2026 Gianluigi Antonelli.
; PianoPulse Windows installer — 64-bit standalone application and VST3.
; The two destination folders are independently selectable by the user.

#define AppName "PianoPulse"
#define AppVersion "1.0.0"
#define AppPublisher "Gianluigi Antonelli"
#define SourceRoot AddBackslash(SourcePath) + "..\.."
#define ReleaseRoot SourceRoot + "\Builds\VisualStudio2022\x64\Release"

[Setup]
AppId={{B796F5DF-D809-4A11-AEA3-4E1F74E1F180}
AppName={#AppName}
AppVersion={#AppVersion}
AppPublisher={#AppPublisher}
DefaultDirName={autopf}\PianoPulse
DisableDirPage=yes
DisableProgramGroupPage=yes
LicenseFile={#SourceRoot}\LICENSE
OutputDir={#SourceRoot}\Releases
OutputBaseFilename=PianoPulse-{#AppVersion}-Windows-Setup
Compression=lzma2/ultra64
SolidCompression=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
; The default install must not relaunch from a network share with another token.
; Users can still choose an all-users install with the standard system folders.
PrivilegesRequired=lowest
PrivilegesRequiredOverridesAllowed=dialog
UninstallDisplayName=PianoPulse

[Types]
Name: "full"; Description: "Full installation"
Name: "custom"; Description: "Custom installation"; Flags: iscustom

[Components]
Name: "standalone"; Description: "PianoPulse App"; Types: full custom
Name: "vst3"; Description: "PianoPulse VST3"; Types: full custom

[Files]
Source: "{#ReleaseRoot}\Standalone Plugin\PianoPulse.exe"; DestDir: "{code:GetStandaloneDir}"; Components: standalone; Flags: ignoreversion
Source: "{#ReleaseRoot}\VST3\PianoPulse.vst3\*"; DestDir: "{code:GetVST3Dir}\PianoPulse.vst3"; Components: vst3; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#SourceRoot}\LICENSE"; DestDir: "{code:GetStandaloneDir}"; Components: standalone; Flags: ignoreversion
Source: "{#SourceRoot}\THIRD_PARTY_NOTICES.md"; DestDir: "{code:GetStandaloneDir}"; Components: standalone; Flags: ignoreversion
Source: "{#SourceRoot}\Grafiche\LICENSE-Manrope-OFL.txt"; DestDir: "{code:GetStandaloneDir}"; Components: standalone; Flags: ignoreversion
Source: "{#SourceRoot}\LICENSE"; DestDir: "{code:GetVST3Dir}\PianoPulse.vst3\Contents\Resources"; Components: vst3; Flags: ignoreversion
Source: "{#SourceRoot}\THIRD_PARTY_NOTICES.md"; DestDir: "{code:GetVST3Dir}\PianoPulse.vst3\Contents\Resources"; Components: vst3; Flags: ignoreversion
Source: "{#SourceRoot}\Grafiche\LICENSE-Manrope-OFL.txt"; DestDir: "{code:GetVST3Dir}\PianoPulse.vst3\Contents\Resources"; Components: vst3; Flags: ignoreversion

[Icons]
Name: "{autoprograms}\PianoPulse"; Filename: "{code:GetStandaloneDir}\PianoPulse.exe"; WorkingDir: "{code:GetStandaloneDir}"; Components: standalone

[Run]
Filename: "{code:GetStandaloneDir}\PianoPulse.exe"; WorkingDir: "{code:GetStandaloneDir}"; Description: "Launch PianoPulse"; Flags: nowait postinstall skipifsilent; Components: standalone

[Code]
var
  StandaloneDirPage: TInputDirWizardPage;
  VST3DirPage: TInputDirWizardPage;

procedure InitializeWizard;
begin
  StandaloneDirPage := CreateInputDirPage(wpSelectComponents,
    'PianoPulse App folder', 'Choose the PianoPulse App folder',
    'Choose where to install the standalone PianoPulse application, then click Next.',
    False, '');
  StandaloneDirPage.Add('Application folder:');
  StandaloneDirPage.Values[0] := ExpandConstant('{autopf}\PianoPulse');

  VST3DirPage := CreateInputDirPage(StandaloneDirPage.ID,
    'PianoPulse VST3 folder', 'Choose the PianoPulse VST3 folder',
    'Choose where to install PianoPulse.vst3, then click Next.',
    False, '');
  VST3DirPage.Add('VST3 folder:');
  VST3DirPage.Values[0] := ExpandConstant('{autocf64}\VST3');
end;

function GetStandaloneDir(Param: String): String;
begin
  Result := StandaloneDirPage.Values[0];
end;

function GetVST3Dir(Param: String): String;
begin
  Result := VST3DirPage.Values[0];
end;

function ShouldSkipPage(PageID: Integer): Boolean;
begin
  Result := False;
  if PageID = StandaloneDirPage.ID then
    Result := not WizardIsComponentSelected('standalone')
  else if PageID = VST3DirPage.ID then
    Result := not WizardIsComponentSelected('vst3');
end;
