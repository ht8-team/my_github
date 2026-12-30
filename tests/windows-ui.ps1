param([Parameter(Mandatory)][System.Diagnostics.Process]$App, [switch]$Startup)
$ErrorActionPreference = 'Stop'
Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
public static class MyGitHubWindow {
    private delegate bool Visit(IntPtr window, IntPtr parameter);
    [DllImport("user32.dll")] private static extern uint GetWindowThreadProcessId(IntPtr window, IntPtr process);
    [DllImport("user32.dll")] private static extern bool EnumThreadWindows(uint thread, Visit visit, IntPtr parameter);
    public static IntPtr FindDialog(IntPtr root,int id) {
        IntPtr match=IntPtr.Zero;
        EnumThreadWindows(GetWindowThreadProcessId(root,IntPtr.Zero),(window,unused)=>{
            if(IsWindowVisible(window) && IsWindowEnabled(window) && IsWindowVisible(GetDlgItem(window,id))) {
                match=window;
                return false;
            }
            return true;
        },IntPtr.Zero);
        return match;
    }
    [DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern IntPtr SendMessageW(IntPtr window, uint msg, IntPtr count, string text);
    [DllImport("user32.dll", CharSet=CharSet.Unicode)] private static extern IntPtr SendMessageW(IntPtr window, uint msg, IntPtr count, System.Text.StringBuilder text);
    public static string Text(IntPtr window,int id) {
        var text=new System.Text.StringBuilder(1024);
        SendMessageW(GetDlgItem(window,id),0x000D,(IntPtr)text.Capacity,text);
        return text.ToString();
    }
    [DllImport("user32.dll")] public static extern IntPtr GetDlgItem(IntPtr window, int id);
    [DllImport("user32.dll")] public static extern bool IsWindowVisible(IntPtr window);
    [DllImport("user32.dll")] public static extern bool IsWindowEnabled(IntPtr window);
    [DllImport("user32.dll")] public static extern bool PostMessageW(IntPtr window, uint msg, IntPtr wParam, IntPtr lParam);
}
'@
$main = $App.MainWindowHandle
function Invoke-MyGitHubButton([IntPtr]$Window, [int]$Id) {
    $button = [MyGitHubWindow]::GetDlgItem($Window, $Id)
    if (!$button -or ![MyGitHubWindow]::IsWindowVisible($button) -or ![MyGitHubWindow]::IsWindowEnabled($button)) {
        throw "Missing or disabled button $Id"
    }
    if (![MyGitHubWindow]::PostMessageW($button, 0x00f5, [IntPtr]::Zero, [IntPtr]::Zero)) {
        throw "Button click failed for $Id"
    }
}
function Wait-MyGitHubDialog([int]$Control) {
    for ($i = 0; $i -lt 100; $i++) {
        $window = [MyGitHubWindow]::FindDialog($main,$Control)
        if ($window -and [MyGitHubWindow]::IsWindowEnabled($window) -and [MyGitHubWindow]::IsWindowVisible($window)) {
            $item = [MyGitHubWindow]::GetDlgItem($window,$Control)
            if ($item -and [MyGitHubWindow]::IsWindowVisible($item)) { return $window }
        }
        Start-Sleep -Milliseconds 100
    }
    throw "Timed out waiting for dialog control $Control"
}
if ($Startup) { . "$PSScriptRoot/windows-startup.ps1"; return }
Invoke-MyGitHubButton $main 1828
$create = Wait-MyGitHubDialog 1829
Invoke-MyGitHubButton $create 2
$null = Wait-MyGitHubDialog 1828
Invoke-MyGitHubButton $main 1650
$clone = Wait-MyGitHubDialog 1654
Invoke-MyGitHubButton $clone 2
$null = Wait-MyGitHubDialog 1650
Invoke-MyGitHubButton $main 1500
$accounts = Wait-MyGitHubDialog 1505
Invoke-MyGitHubButton $accounts 2
$null = Wait-MyGitHubDialog 1500
Invoke-MyGitHubButton $main 1501
$library = Wait-MyGitHubDialog 1507
Invoke-MyGitHubButton $library 1507
$editor = Wait-MyGitHubDialog 1506
Invoke-MyGitHubButton $editor 2
$library = Wait-MyGitHubDialog 1507
Invoke-MyGitHubButton $library 2
$null = Wait-MyGitHubDialog 1500
Write-Output 'Account directory, proxy library and route editor opened and closed successfully.'
Invoke-MyGitHubButton $main 1943
