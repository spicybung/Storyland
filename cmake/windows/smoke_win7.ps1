param(
    [Parameter(Mandatory = $true)]
    [string]$Executable,
    [ValidateRange(1, 300)]
    [int]$Seconds = 20,
    [string]$ReportPath,
    [switch]$KeepOpen
)

# Windows 7 ships Windows PowerShell 2.0. Avoid newer PowerShell features.
$ErrorActionPreference = 'Stop'
$messages = New-Object System.Collections.Generic.List[string]
$process = $null
$windowSeen = $false
$started = $false
$exited = $false
$exitCode = $null
$result = 1

function Add-ReportLine([string]$Line) {
    [void]$messages.Add($Line)
    Write-Output $Line
}

try {
    $file = Get-Item -LiteralPath $Executable
    if ($file.PSIsContainer -or $file.Extension -ine '.exe') {
        throw 'Executable must name a Storyland .exe file.'
    }
    if ($ReportPath -and (Test-Path -LiteralPath $ReportPath)) {
        throw 'The report path already exists. Choose a new path; existing files are not overwritten.'
    }

    $os = Get-WmiObject Win32_OperatingSystem
    $startedAt = [DateTime]::Now
    Add-ReportLine 'Storyland Windows startup smoke test'
    Add-ReportLine ("Started: {0}" -f $startedAt.ToString('o'))
    Add-ReportLine ("Operating system: {0}; version {1}; build {2}; service pack {3}" -f `
        $os.Caption, $os.Version, $os.BuildNumber, $os.ServicePackMajorVersion)
    Add-ReportLine ("Operating system architecture: {0}" -f $os.OSArchitecture)
    Add-ReportLine ("Executable: {0}" -f $file.FullName)
    Add-ReportLine ("Executable size: {0} bytes" -f $file.Length)
    Add-ReportLine ("Executable version: {0}" -f $file.VersionInfo.FileVersion)
    $hash = [System.Security.Cryptography.SHA256]::Create()
    try {
        $stream = [System.IO.File]::Open($file.FullName, [System.IO.FileMode]::Open, `
            [System.IO.FileAccess]::Read, [System.IO.FileShare]::ReadWrite)
        try {
            $digest = $hash.ComputeHash($stream)
            Add-ReportLine ("SHA-256: {0}" -f ([BitConverter]::ToString($digest).Replace('-', '').ToLowerInvariant()))
        } finally {
            $stream.Dispose()
        }
    } finally {
        $hash.Dispose()
    }
    Add-ReportLine ("Observation period: {0} seconds" -f $Seconds)
    Add-ReportLine 'Optional dependency files present (presence alone does not prove compatibility):'
    $systemDirectory = [Environment]::GetFolderPath([Environment+SpecialFolder]::System)
    foreach ($name in @('d3dcompiler_47.dll', 'd3dcompiler_46.dll', 'd3dcompiler_43.dll', `
            'SDL2.dll', 'libespeak-ng.dll', 'avcodec-61.dll', 'avformat-61.dll', `
            'msvcp140.dll', 'vcruntime140.dll', 'vcruntime140_1.dll', 'ucrtbase.dll')) {
        $local = Test-Path -LiteralPath (Join-Path $file.DirectoryName $name)
        $system = Test-Path -LiteralPath (Join-Path $systemDirectory $name)
        if ($local -or $system) { Add-ReportLine ("  {0}: app={1}; system={2}" -f $name, $local, $system) }
    }

    $process = Start-Process -FilePath $file.FullName -WorkingDirectory $file.DirectoryName -PassThru
    $started = $true
    Add-ReportLine ("Launched process ID: {0}" -f $process.Id)
    $deadline = [DateTime]::UtcNow.AddSeconds($Seconds)
    while ([DateTime]::UtcNow -lt $deadline) {
        $process.Refresh()
        if ($process.HasExited) {
            $exited = $true
            $exitCode = $process.ExitCode
            break
        }
        if ($process.MainWindowHandle -ne [IntPtr]::Zero) {
            $windowSeen = $true
        }
        Start-Sleep -Milliseconds 250
    }
    $process.Refresh()
    if ($process.HasExited) {
        $exited = $true
        $exitCode = $process.ExitCode
        Add-ReportLine ("Result: process exited during observation; exit code {0} (0x{1:X8})." -f `
            $exitCode, ([BitConverter]::ToUInt32([BitConverter]::GetBytes([int]$exitCode), 0)))
    } else {
        Add-ReportLine ("Result: process remained running for {0} seconds." -f $Seconds)
        Add-ReportLine ("A main window was observed: {0}" -f $windowSeen)
        if ($windowSeen) { Add-ReportLine ("Last main window title: {0}" -f $process.MainWindowTitle) }
        try {
            Add-ReportLine 'Loaded modules (runtime-loaded dependencies only):'
            foreach ($module in $process.Modules) {
                Add-ReportLine ("  {0} | {1} | {2}" -f $module.ModuleName, $module.FileVersionInfo.FileVersion, $module.FileName)
            }
        } catch {
            Add-ReportLine ("Loaded modules could not be inspected: {0}" -f $_.Exception.Message)
        }
        if ($windowSeen) { $result = 0 }
    }
    $crashFile = Join-Path ([System.IO.Path]::GetTempPath()) ("StorylandCrash_{0}.txt" -f $process.Id)
    if (Test-Path -LiteralPath $crashFile) {
        $crashInfo = Get-Item -LiteralPath $crashFile
        if ($crashInfo.LastWriteTime -ge $startedAt) {
            Add-ReportLine ("Crash report: {0}" -f $crashInfo.FullName)
            Add-ReportLine 'Crash report contents:'
            foreach ($line in (Get-Content -LiteralPath $crashInfo.FullName -ErrorAction Continue)) {
                Add-ReportLine ("  {0}" -f $line)
            }
        }
    }
    Add-ReportLine 'This checks startup only. A visible window can be an error dialog; verify it manually.'
    Add-ReportLine 'Test loading game data, gameplay, sound, video, and each intended renderer separately.'
    Add-ReportLine 'Statically linked FFmpeg and SDL components do not appear as separate loaded modules.'
} catch {
    Add-ReportLine ("Smoke test error: {0}" -f $_.Exception.Message)
} finally {
    if ($started -and -not $KeepOpen) {
        try {
            $process.Refresh()
            if (-not $process.HasExited) {
                if ($process.MainWindowHandle -ne [IntPtr]::Zero) { [void]$process.CloseMainWindow() }
                if (-not $process.WaitForExit(2000)) { $process.Kill(); $process.WaitForExit() }
                Add-ReportLine 'Closed the process launched by this test.'
            }
        } catch {
            Add-ReportLine ("Could not close the test process: {0}" -f $_.Exception.Message)
            $result = 1
        }
    } elseif ($started -and $KeepOpen -and -not $exited) {
        Add-ReportLine 'Left the test process open because -KeepOpen was supplied.'
    }
    if ($ReportPath) {
        try {
            $reportStream = [System.IO.File]::Open($ReportPath, [System.IO.FileMode]::CreateNew, `
                [System.IO.FileAccess]::Write, [System.IO.FileShare]::Read)
            try {
                $encoding = New-Object System.Text.UTF8Encoding($true)
                $report = New-Object System.IO.StreamWriter($reportStream, $encoding)
                try {
                    foreach ($line in $messages) { $report.WriteLine($line) }
                } finally {
                    $report.Dispose()
                }
            } finally {
                $reportStream.Dispose()
            }
        } catch {
            Write-Error ("Could not create the report without overwriting an existing file: {0}" -f $_.Exception.Message) -ErrorAction Continue
            $result = 1
        }
    }
}
exit $result
