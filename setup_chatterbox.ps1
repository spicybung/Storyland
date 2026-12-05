param(
    [Parameter(ValueFromRemainingArguments = $true)]
    [string[]] $SetupArguments
)

# PowerShell's -File binder splits unrecognized option=value arguments at
# colons, including Windows drive letters and voice:language references.
$processArguments = [Environment]::GetCommandLineArgs()
for ($index = 1; $index + 1 -lt $processArguments.Count; $index++) {
    if (-not [string]::Equals($processArguments[$index], '-File', [StringComparison]::OrdinalIgnoreCase)) {
        continue
    }
    $entryScript = [System.IO.Path]::GetFullPath($processArguments[$index + 1])
    $currentScript = [System.IO.Path]::GetFullPath($PSCommandPath)
    if ([string]::Equals($entryScript, $currentScript, [StringComparison]::OrdinalIgnoreCase)) {
        $SetupArguments = @()
        for ($argumentIndex = $index + 2; $argumentIndex -lt $processArguments.Count; $argumentIndex++) {
            $SetupArguments += $processArguments[$argumentIndex]
        }
    }
    break
}

$ErrorActionPreference = 'Stop'
$setupExitCode = 1

function Find-VoicePython {
    $candidates = @()
    if ($env:STORYLAND_SETUP_PYTHON) {
        $candidates += @{ Executable = $env:STORYLAND_SETUP_PYTHON; Arguments = @() }
    }
    $launcher = Get-Command py.exe -ErrorAction SilentlyContinue
    if ($launcher) {
        foreach ($version in @('-3.12', '-3.11', '-3.10', '-3.13')) {
            $candidates += @{ Executable = $launcher.Source; Arguments = @($version) }
        }
    }
    foreach ($name in @('python.exe', 'python3.exe')) {
        $command = Get-Command $name -ErrorAction SilentlyContinue
        if ($command) {
            $candidates += @{ Executable = $command.Source; Arguments = @() }
        }
    }
    $probe = "import struct,sys; sys.exit(0 if struct.calcsize('P')==8 and (3,10)<=sys.version_info[:2]<(3,14) else 1)"
    foreach ($candidate in $candidates) {
        $probeArguments = @($candidate.Arguments) + @('-I', '-B', '-c', $probe)
        try {
            & $candidate.Executable @probeArguments 2>$null | Out-Null
            if ($LASTEXITCODE -eq 0) { return $candidate }
        } catch {
            continue
        }
    }
    throw '64-bit Python 3.10 to 3.13 was not found. Install Python 3.12, or set STORYLAND_SETUP_PYTHON to its python.exe.'
}

try {
    $sourceScript = Join-Path $PSScriptRoot 'src\audio\setup_neural_voice.py'
    $packagedScript = Join-Path $PSScriptRoot 'setup_neural_voice.py'
    $arguments = @('-I', '-B')
    $destinationArguments = @()
    if (Test-Path -LiteralPath $sourceScript -PathType Leaf) {
        $script = $sourceScript
        $hasDestination = @($SetupArguments | Where-Object {
            $_ -eq '--output' -or $_ -eq '--storyland-executable' -or
            $_ -like '--output=*' -or $_ -like '--storyland-executable=*'
        }).Count -gt 0
        if (-not $hasDestination) {
            $executable = Join-Path $PSScriptRoot 'build-msvc\Release\Storyland.exe'
            if (-not (Test-Path -LiteralPath $executable -PathType Leaf)) {
                throw 'Build Storyland with build_msvc.bat first, or pass --storyland-executable followed by the path to Storyland.exe.'
            }
            $destinationArguments = @('--storyland-executable', $executable)
        }
    } elseif (Test-Path -LiteralPath $packagedScript -PathType Leaf) {
        $script = $packagedScript
    } else {
        throw 'setup_neural_voice.py is missing. Extract the complete Storyland package and build it again.'
    }
    $python = Find-VoicePython
    $arguments = @($python.Arguments) + $arguments + @($script, '--interactive') +
        $destinationArguments + @($SetupArguments)
    Write-Host 'Storyland Chatterbox setup - English / Russian'
    & $python.Executable @arguments
    $setupExitCode = $LASTEXITCODE
} catch {
    Write-Host ('ERROR: ' + $_.Exception.Message) -ForegroundColor Red
}
exit $setupExitCode
