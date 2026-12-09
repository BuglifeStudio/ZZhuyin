; ZZhuyin (Z注音) Inno Setup Installer Script
; Supports building separate x64, arm64, and x86 installers via /DArch=x64, /DArch=arm64, or /DArch=x86
;
; Example:
;   iscc /DArch=x64 /DAppVersion=0.3.9 /DBuildDir=..\build-release /DZDictFile=..\dist\zzhuyin.zdict /O..\dist installer\zzhuyin.iss
;   iscc /DArch=arm64 /DAppVersion=0.3.9 /DBuildDir=..\build-release-arm64 /DZDictFile=..\dist\zzhuyin.zdict /O..\dist installer\zzhuyin.iss
;   iscc /DArch=x86 /DAppVersion=0.3.9 /DBuildDir=..\build-release-x86 /DZDictFile=..\dist\zzhuyin.zdict /O..\dist installer\zzhuyin.iss

#ifndef Arch
  #define Arch "x64"
#endif

#ifndef AppVersion
  #define AppVersion "0.3.9"
#endif

#ifndef BuildDir
  #if Arch == "x64"
    #define BuildDir "..\build-release"
  #elif Arch == "arm64"
    #define BuildDir "..\build-release-arm64"
  #else
    #define BuildDir "..\build-release-x86"
  #endif
#endif

#ifndef BuildDirX86
  #define BuildDirX86 "..\build-release-x86"
#endif

#ifndef ZDictFile
  #define ZDictFile "..\dist\zzhuyin.zdict"
#endif

#define AppName "Z注音"
#define AppPublisher "Buglife Corporation"
#define AppURL "https://github.com/BuglifeStudio/ZZhuyin"
#define TipId "0404:{{8E4A7C31-2B5D-4F19-9A63-7D1E4B8C2A01}{{8E4A7C31-2B5D-4F19-9A63-7D1E4B8C2A02}"

[Setup]
#if Arch == "x64"
AppId={{8E4A7C31-2B5D-4F19-9A63-7D1E4B8C2A10}
AppName={#AppName} (x64/x86)
AppVerName={#AppName} {#AppVersion} (x64/x86)
DefaultDirName={autopf}\ZZhuyin
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
OutputBaseFilename=ZZhuyin-Setup-{#AppVersion}-x64
#elif Arch == "arm64"
AppId={{8E4A7C31-2B5D-4F19-9A63-7D1E4B8C2A12}
AppName={#AppName} (ARM64)
AppVerName={#AppName} {#AppVersion} (ARM64)
DefaultDirName={autopf}\ZZhuyin
ArchitecturesAllowed=arm64
ArchitecturesInstallIn64BitMode=arm64
OutputBaseFilename=ZZhuyin-Setup-{#AppVersion}-arm64
#else
AppId={{8E4A7C31-2B5D-4F19-9A63-7D1E4B8C2A11}
AppName={#AppName} (x86)
AppVerName={#AppName} {#AppVersion} (x86)
DefaultDirName={commonpf32}\ZZhuyin
ArchitecturesAllowed=x86compatible
OutputBaseFilename=ZZhuyin-Setup-{#AppVersion}-x86
#endif

AppVersion={#AppVersion}
AppPublisher={#AppPublisher}
AppPublisherURL={#AppURL}
AppSupportURL={#AppURL}
AppUpdatesURL={#AppURL}/releases
DisableProgramGroupPage=yes
LicenseFile=..\LICENSE
PrivilegesRequired=admin
Compression=lzma2/ultra64
SolidCompression=yes
WizardStyle=modern
SetupIconFile=..\src\tsf\zzhuyin.ico
UninstallDisplayIcon={app}\zzhuyin_tsf.dll,0
#if Arch == "x64"
UninstallDisplayName={#AppName} (x64/x86)
#else
UninstallDisplayName={#AppName} ({#Arch})
#endif
CloseApplications=no

[Languages]
Name: "default"; MessagesFile: "compiler:Default.isl"

[Files]
Source: "{#BuildDir}\zzhuyin_tsf.dll"; DestDir: "{app}"; Flags: ignoreversion restartreplace uninsrestartdelete
#if Arch == "x64"
Source: "{#BuildDirX86}\zzhuyin_tsf.dll"; DestDir: "{app}\x86"; Flags: ignoreversion restartreplace uninsrestartdelete
#endif
Source: "{#ZDictFile}"; DestDir: "{app}"; DestName: "zzhuyin.zdict"; Flags: ignoreversion; AfterInstall: RegisterTsfDlls
Source: "..\LICENSE"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\README.md"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\CHANGELOG.md"; DestDir: "{app}"; Flags: ignoreversion

[Run]
; Add ZZhuyin TIP to the logged-in user's Windows 10/11 keyboard list (TSF DLLs are registered in RegisterTsfDlls during [Files], before [Run])
Filename: "{sys}\WindowsPowerShell\v1.0\powershell.exe"; Parameters: "-NoProfile -ExecutionPolicy Bypass -Command ""$t='{#TipId}'; $l=Get-WinUserLanguageList; $z=$l | Where-Object {{$_.LanguageTag -like 'zh-Hant*' -or $_.LanguageTag -eq 'zh-TW'} | Select-Object -First 1; if (-not $z) {{ $z=$l | Where-Object {{$_.LanguageTag -like 'zh*'} | Select-Object -First 1 }; if ($z -and -not ($z.InputMethodTips -contains $t)) {{ $z.InputMethodTips.Add($t); Set-WinUserLanguageList $l -Force -WarningAction SilentlyContinue }"""; StatusMsg: "正在將 Z注音 加入系統鍵盤清單..."; Flags: runhidden waituntilterminated runasoriginaluser

[UninstallRun]
; Remove ZZhuyin TIP from all entries in the user's keyboard list
Filename: "{sys}\WindowsPowerShell\v1.0\powershell.exe"; Parameters: "-NoProfile -ExecutionPolicy Bypass -Command ""$t='{#TipId}'; $l=Get-WinUserLanguageList; $changed=$false; foreach ($z in $l) {{ if ($z.InputMethodTips -contains $t) {{ [void]$z.InputMethodTips.Remove($t); $changed=$true } }; if ($changed) {{ Set-WinUserLanguageList $l -Force -WarningAction SilentlyContinue }"""; RunOnceId: "RemoveZZhuyinTip"; Flags: runhidden waituntilterminated
#if Arch == "x64"
; Unregister 32-bit TSF COM server
Filename: "{syswow64}\regsvr32.exe"; Parameters: "/u /s ""{app}\x86\zzhuyin_tsf.dll"""; RunOnceId: "UnregZZhuyinDllX86"; Flags: runhidden waituntilterminated
#endif
; Unregister TSF COM server
Filename: "{sys}\regsvr32.exe"; Parameters: "/u /s ""{app}\zzhuyin_tsf.dll"""; RunOnceId: "UnregZZhuyinDll"; Flags: runhidden waituntilterminated

[Code]
const
  TipProfileRegKey = 'SOFTWARE\Microsoft\CTF\TIP\{8E4A7C31-2B5D-4F19-9A63-7D1E4B8C2A01}\LanguageProfile\0x00000404\{8E4A7C31-2B5D-4F19-9A63-7D1E4B8C2A02}';

procedure RegisterTsfDlls;
var
  RegSvrPath: string;
  DllPath: string;
  ResultCode: Integer;
#if Arch == "x64"
  RegSvrX86Path: string;
  DllX86Path: string;
  ResultCodeX86: Integer;
#endif
begin
#if Arch == "x64"
  // Register 32-bit compatibility DLL first so the 64-bit DLL remains the primary TIP IconFile owner.
  RegSvrX86Path := ExpandConstant('{syswow64}\regsvr32.exe');
  DllX86Path := ExpandConstant('{app}\x86\zzhuyin_tsf.dll');
  if not Exec(RegSvrX86Path, '/s "' + DllX86Path + '"', '', SW_HIDE, ewWaitUntilTerminated, ResultCodeX86) or (ResultCodeX86 <> 0) then
  begin
    Log('Warning: x86 regsvr32 failed for ' + DllX86Path + ' (code ' + IntToStr(ResultCodeX86) + ')');
  end;
#endif

  RegSvrPath := ExpandConstant('{sys}\regsvr32.exe');
  DllPath := ExpandConstant('{app}\zzhuyin_tsf.dll');
  if not Exec(RegSvrPath, '/s "' + DllPath + '"', '', SW_HIDE, ewWaitUntilTerminated, ResultCode) or
     (ResultCode <> 0) or
     (not RegKeyExists(HKLM, TipProfileRegKey)) then
  begin
    Log('Error: regsvr32 failed for ' + DllPath + ' (code ' + IntToStr(ResultCode) + ')');
    if not WizardSilent then
    begin
      MsgBox(
        '註冊 Z注音 輸入法元件失敗 (代碼: ' + IntToStr(ResultCode) + ')。' + #13#10 +
        '檔案路徑: ' + DllPath + #13#10 + #13#10 +
        '請確認防毒軟體未攔截註冊，或以系統管理員身分執行:' + #13#10 +
        'regsvr32 "' + DllPath + '"',
        mbError, MB_OK);
    end;
  end;
end;
