LR"powershell(
$ErrorActionPreference = 'Stop'
$handoff = $null
$ready = $null
try {
    if (-not $fromDesktop) {
        # steam must stop tracking the old game's process tree before launching again
        $shell = New-Object -ComObject Shell.Application
        $window = 0
        $desktop = $shell.Windows().FindWindowSW(0, 0, 8, [ref]$window, 1)
        if (-not $desktop) { throw 'The Windows desktop is unavailable for automatic restart.' }
        $source = '$fromDesktop=$true; ' + $MyInvocation.MyCommand.ScriptBlock.ToString()
        $encoded = [Convert]::ToBase64String([Text.Encoding]::Unicode.GetBytes($source))
        $desktop.Document.Application.ShellExecute((Join-Path $PSHOME 'powershell.exe'),
            "-NoProfile -NonInteractive -WindowStyle Hidden -EncodedCommand $encoded", '', 'open', 0)
        return
    }

    $gameName = 'CrashBandicootNSaneTrilogy'
    $handoff = [IO.MemoryMappedFiles.MemoryMappedFile]::OpenExisting(
        $restartMapping, [IO.MemoryMappedFiles.MemoryMappedFileRights]::ReadWrite)
    $previous = Get-Process -Id $oldId -ErrorAction SilentlyContinue
    if ($previous -and ($previous.ProcessName -ine $gameName -or $previous.StartTime.ToFileTimeUtc() -ne $created)) {
        throw 'The NST process changed before restart.'
    }
    if ($manualRestart) {
        # the game stays open until the player quits and relaunches it
        $ready = $handoff.CreateViewAccessor(0, 4)
        $ready.Write([long]0, [int]1)
        $deadline = [DateTime]::UtcNow.AddMinutes(5)
        while ($ready.ReadInt32(0) -eq 1 -and [DateTime]::UtcNow -lt $deadline) {
            Start-Sleep -Milliseconds 100
        }
        return
    }

    $steam = Get-ItemPropertyValue -LiteralPath 'HKCU:\Software\Valve\Steam' -Name SteamExe -ErrorAction SilentlyContinue
    if (-not $steam -or -not (Test-Path -LiteralPath $steam -PathType Leaf)) {
        $install = Get-ItemPropertyValue -LiteralPath 'HKLM:\SOFTWARE\WOW6432Node\Valve\Steam' -Name InstallPath -ErrorAction SilentlyContinue
        if ($install) { $steam = Join-Path $install 'steam.exe' }
    }
    if (-not $steam -or -not (Test-Path -LiteralPath $steam -PathType Leaf)) { throw 'Steam could not be found.' }

    if ($previous -and (-not $previous.CloseMainWindow() -or -not $previous.WaitForExit(15000))) {
        throw 'NST did not close during the automatic restart.'
    }

    $runningKey = 'HKCU:\Software\Valve\Steam\Apps\731490'
    $deadline = [DateTime]::UtcNow.AddSeconds(20)
    while ((Get-ItemPropertyValue -LiteralPath $runningKey -Name Running -ErrorAction SilentlyContinue) -eq 1) {
        if (Get-Process -Name $gameName -ErrorAction SilentlyContinue) { return }
        if ([DateTime]::UtcNow -ge $deadline) { throw 'Steam still reports NST as running.' }
        Start-Sleep -Milliseconds 200
    }
    if (Get-Process -Name $gameName -ErrorAction SilentlyContinue) { return }
    $ready = $handoff.CreateViewAccessor(0, 4)
    $ready.Write([long]0, [int]1)
    # NST can exit during startup if it receives unrecognized arguments
    Start-Process -FilePath $steam -ArgumentList @('-applaunch', '731490') -WindowStyle Hidden
    $deadline = [DateTime]::UtcNow.AddSeconds(30)
    while (-not (Get-Process -Name $gameName -ErrorAction SilentlyContinue)) {
        if ([DateTime]::UtcNow -ge $deadline) { throw 'Steam did not start NST.' }
        Start-Sleep -Milliseconds 200
    }
    # keep the handoff alive until the new startup worker consumes it
    $deadline = [DateTime]::UtcNow.AddSeconds(15)
    while ($ready.ReadInt32(0) -eq 1 -and [DateTime]::UtcNow -lt $deadline) {
        Start-Sleep -Milliseconds 100
    }
} catch {
    if ($manualRestart) { return }
    Add-Type -AssemblyName System.Windows.Forms
    [void][Windows.Forms.MessageBox]::Show("$($_.Exception.Message)`n`nClose NST if it is open, then press Play in Steam.",
        'Crash NST Archipelago')
} finally {
    if ($ready) {
        $ready.Write([long]0, [int]0)
        $ready.Dispose()
    }
    if ($handoff) { $handoff.Dispose() }
}
)powershell"
