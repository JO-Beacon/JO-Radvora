; JO-Radvora.iss - Inno Setup 安装脚本
; 生成 Windows 安装程序（带安装向导、开始菜单、卸载功能）
; 编译命令: "C:\Program Files\Inno Setup 7\ISCC.exe" installer\JO-Radvora.iss

[Setup]
AppName=JO-Radvora
AppVersion=0.1.0
AppPublisher=JO-Radvora Team
AppPublisherURL=https://github.com/your-repo
AppSupportURL=https://github.com/your-repo
AppUpdatesURL=https://github.com/your-repo
DefaultDirName={autopf}\JO-Radvora
DefaultGroupName=JO-Radvora
AllowNoIcons=yes
; TODO: 后续提供 LICENSE / README.md / icon.ico 后取消注释
; LicenseFile=LICENSE
; InfoBeforeFile=README.md
; SetupIconFile=installer\icon.ico
OutputDir=release
OutputBaseFilename=JO-Radvora-Setup
Compression=lzma2/ultra64
SolidCompression=yes
WizardStyle=modern
PrivilegesRequired=lowest
PrivilegesRequiredOverridesAllowed=dialog
MinVersion=10.0
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible

; 卸载设置
UninstallDisplayIcon={app}\JO-Radvora.exe
UninstallDisplayName=JO-Radvora

[Languages]
; 注: Inno Setup 7.0.1-beta 未内置简体中文 .isl，暂用英文。
; 后续如需中文：从官方非官方语言包下载 ChineseSimplified.isl 放入
; C:\Program Files\Inno Setup 7\Languages\ 后取消下行注释。
; Name: "chinesesimplified"; MessagesFile: "compiler:Languages\ChineseSimplified.isl"
Name: "english"; MessagesFile: "compiler:Default.isl"

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"; Flags: unchecked
Name: "quicklaunchicon"; Description: "{cm:CreateQuickLaunchIcon}"; GroupDescription: "{cm:AdditionalIcons}"; Flags: unchecked; OnlyBelowVersion: 6.1; Check: not IsWin64

[Code]
// 检测 VC++ 2015-2022 x64 运行库是否已安装
// 注册表路径：HKLM\SOFTWARE\Microsoft\VisualStudio\14.0\VC\Runtimes\x64
// Installed 字段为 1 表示已安装
function VCRedistInstalled: Boolean;
var
    installed: Cardinal;
begin
    Result := RegQueryDWordValue(HKLM, 'SOFTWARE\Microsoft\VisualStudio\14.0\VC\Runtimes\x64', 'Installed', installed) and (installed = 1);
    // 32 位 Windows 上注册表重定向：尝试 32 位视图
    if not Result then
        Result := RegQueryDWordValue(HKLM, 'SOFTWARE\WOW6432Node\Microsoft\VisualStudio\14.0\VC\Runtimes\x64', 'Installed', installed) and (installed = 1);
end;

[Files]
; SourcePath 相对 .iss 文件所在目录(installer/)，需用 .. 退到项目根
; 主程序
Source: "..\dist\JO-Radvora\JO-Radvora.exe"; DestDir: "{app}"; Flags: ignoreversion
; 关卡数据（整个 levels 目录）
Source: "..\dist\JO-Radvora\levels\*"; DestDir: "{app}\levels"; Flags: ignoreversion recursesubdirs createallsubdirs

; ── VC++ 运行库（/MD 构建必需）──
; 方案：安装时检查并静默安装 VCRedist x64。
; 文件来源：微软官方 https://aka.ms/vs/17/release/vc_redist.x64.exe
; 放在 installer/ 目录下，随安装包一起分发。
Source: "vc_redist.x64.exe"; DestDir: "{tmp}"; Flags: deleteafterinstall; Check: not VCRedistInstalled

[Icons]
Name: "{group}\JO-Radvora"; Filename: "{app}\JO-Radvora.exe"
Name: "{group}\{cm:UninstallProgram,JO-Radvora}"; Filename: "{uninstallexe}"
Name: "{autodesktop}\JO-Radvora"; Filename: "{app}\JO-Radvora.exe"; Tasks: desktopicon
Name: "{userappdata}\Microsoft\Internet Explorer\Quick Launch\JO-Radvora"; Filename: "{app}\JO-Radvora.exe"; Tasks: quicklaunchicon

[Run]
; 安装 VC++ 运行库（如果未安装）
Filename: "{tmp}\vc_redist.x64.exe"; Parameters: "/install /quiet /norestart"; StatusMsg: "Installing VC++ 2015-2022 x64 runtime..."; Check: not VCRedistInstalled
; 启动游戏
Filename: "{app}\JO-Radvora.exe"; Description: "{cm:LaunchProgram,JO-Radvora}"; Flags: nowait postinstall skipifsilent

[UninstallDelete]
Type: filesandordirs; Name: "{app}"