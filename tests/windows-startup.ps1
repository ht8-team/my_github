# Runs in the windows-ui.ps1 harness with a fresh, portable EXE on the Actions runner.
$exe = $App.Path
$root = Split-Path $exe
$repository = Join-Path $root '启动 工作区'
$linked = Join-Path $root 'linked checkout'
$session = Join-Path $root 'MyGitHub.data/session/0.dpapi'
$library = Join-Path $root 'MyGitHub.data/local-repositories/0.dpapi'
function Wait-StartupCondition([scriptblock]$Condition, [string]$Description) {
    for ($attempt=0; $attempt -lt 150; $attempt++) {
        if ($App.HasExited) { throw "Process exited waiting for $Description" }
        if (& $Condition) { return }
        Start-Sleep -Milliseconds 100
    }
    throw "Timed out waiting for $Description. Status $([MyGitHubWindow]::Text($main,1026))"
}
function Open-StartupRepository([string]$Folder) {
    Invoke-MyGitHubButton $main 1608
    $dialog = Wait-MyGitHubDialog 1900
    $edit = [MyGitHubWindow]::GetDlgItem($dialog,1900)
    if (![MyGitHubWindow]::SendMessageW($edit,12,0,$Folder)) { throw 'Failed to enter repository path' }
    Wait-StartupCondition { [MyGitHubWindow]::IsWindowEnabled([MyGitHubWindow]::GetDlgItem($dialog,1)) } 'repository inspection'
    Invoke-MyGitHubButton $dialog 1
}
function Assert-StartupBranch([string]$Branch) {
    $null = Wait-MyGitHubDialog 1602
    Wait-StartupCondition { [MyGitHubWindow]::Text($main,1601) -eq $Branch -and
        [MyGitHubWindow]::IsWindowEnabled([MyGitHubWindow]::GetDlgItem($main,1602)) } "changes on $Branch"
}
function Close-StartupWindow {
    Invoke-MyGitHubButton $main 1943
    if (!$App.WaitForExit(10000) -or $App.ExitCode -ne 0) { throw 'Failed to close window' }
}
function Start-StartupWindow {
    $script:App = Start-Process $exe -PassThru
    if (!$App.WaitForInputIdle(15000)) { throw 'Restart failed' }
    Wait-StartupCondition { $App.Refresh(); $App.MainWindowHandle -ne 0 } 'main window'
    $script:main = $App.MainWindowHandle
}
function Get-StartupState {
    $head = git -C $repository rev-parse HEAD
    $index = git -C $repository ls-files --stage
    $file = (Get-FileHash "$repository/file.txt").Hash
    if (!$head -or !$index -or !$file) { throw 'Incomplete Git state' }
    return "$head $index $file"
}
try {
    git init -b main $repository
    Set-Content "$repository/file.txt" 'base'
    git -C $repository add file.txt
    git -C $repository -c user.name=Test -c user.email=test@example.invalid commit -m initial
    Set-Content "$repository/file.txt" 'staged'
    git -C $repository add file.txt
    Set-Content "$repository/file.txt" 'unstaged'
    $before = Get-StartupState
    $null = Wait-MyGitHubDialog 1608
    Open-StartupRepository $repository
    Assert-StartupBranch 'main'
    Close-StartupWindow
    $saved = (Get-FileHash $session).Hash
    $recent = (Get-FileHash $library).Hash
    git -C $repository branch -m renamed
    Start-StartupWindow
    Assert-StartupBranch 'renamed'
    # Drive the same activation messages as an Alt+Tab round trip while a
    # separate Git process changes the current branch outside the client.
    if (![MyGitHubWindow]::PostMessageW($main,0x1C,0,0)) { throw 'Window deactivation failed' }
    git -C $repository branch -m external
    if (![MyGitHubWindow]::PostMessageW($main,0x1C,1,0)) { throw 'Window activation failed' }
    Assert-StartupBranch 'external'
    Write-Output 'PASS focus refresh picked up an external Git branch rename in the packaged application'
    if ((Get-StartupState) -ne $before -or (Get-FileHash $session).Hash -ne $saved -or
        (Get-FileHash $library).Hash -ne $recent) { throw 'Restart changed repository or saved selection' }
    Close-StartupWindow
    Write-Output 'PASS startup restored current branch and preserved index, worktree, session and recent order'

    Move-Item $repository "$repository.previous"
    Start-StartupWindow
    Wait-StartupCondition { [MyGitHubWindow]::Text($main,1026) -like '*Ctrl+T*' } 'missing directory fallback'
    $null = Wait-MyGitHubDialog 1608
    Close-StartupWindow
    git init -b impostor $repository
    Start-StartupWindow
    Wait-StartupCondition { [MyGitHubWindow]::Text($main,1026) -like '*Ctrl+T*' } 'replacement directory fallback'
    $null = Wait-MyGitHubDialog 1608
    Write-Output 'PASS startup rejected missing and replacement directories without a modal prompt'

    git -C "$repository.previous" worktree add -b side $linked
    Open-StartupRepository $linked
    Assert-StartupBranch 'side'
    Close-StartupWindow
    Start-StartupWindow
    Assert-StartupBranch 'side'
    if (![MyGitHubWindow]::PostMessageW($main,0x111,1850,0)) { throw 'Options command failed' }
    $options = Wait-MyGitHubDialog 1851
    $navigation = [MyGitHubWindow]::GetDlgItem($options,1851)
    # LB_SELECTSTRING changes the selected row but does not send LBN_SELCHANGE.
    $advanced = [MyGitHubWindow]::SendMessageW($navigation,0x018C,[IntPtr](-1),'高级')
    if ($advanced.ToInt64() -lt 0 -or ![MyGitHubWindow]::PostMessageW($options,0x111,(0x10000 -bor 1851),$navigation)) {
        throw 'Failed to select Advanced preferences'
    }
    $null = Wait-MyGitHubDialog 2185
    $null = Wait-MyGitHubDialog 2202
    Invoke-MyGitHubButton $options 2185
    Invoke-MyGitHubButton $options 1
    $null = Wait-MyGitHubDialog 1602
    Close-StartupWindow
    Start-StartupWindow
    $null = Wait-MyGitHubDialog 1644
    Wait-StartupCondition { [MyGitHubWindow]::IsWindowEnabled([MyGitHubWindow]::GetDlgItem($main,1608)) } 'welcome page'
    Close-StartupWindow
    Write-Output 'PASS startup restored a linked worktree and respected the opt-out while keeping the library'
} finally {
    if (!$App.HasExited) { $App.Kill() }
}
