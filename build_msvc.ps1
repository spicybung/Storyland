$ErrorActionPreference = 'Stop'
$sourceDirectory = $PSScriptRoot
$buildDirectory = Join-Path $sourceDirectory 'build-msvc'
$configuration = 'Release'
$logPath = Join-Path $buildDirectory 'build.log'
$buildExitCode = 1
$transcriptStarted = $false
$buildLock = $null

function Find-ExistingFile {
    param([string[]] $Candidates)
    foreach ($candidate in $Candidates) {
        if ($candidate -and (Test-Path -LiteralPath $candidate -PathType Leaf)) {
            return (Get-Item -LiteralPath $candidate).FullName
        }
    }
    return $null
}

function Invoke-BuildCommand {
    param([string] $Executable, [string[]] $CommandArguments)
    & $Executable @CommandArguments
    if ($LASTEXITCODE -ne 0) {
        throw "Command failed with exit code ${LASTEXITCODE}: $Executable"
    }
}

function Get-ExecutableSourceId {
    param([string] $Path, [switch] $RequireIdentity)
    if (-not (Test-Path -LiteralPath $Path -PathType Leaf)) {
        if ($RequireIdentity) { throw "The built program was not found: $Path" }
        return $null
    }
    $versionInfo = [System.Diagnostics.FileVersionInfo]::GetVersionInfo($Path)
    $comments = [string] $versionInfo.Comments
    $sourceMatch = [regex]::Match($comments, '\ASource SHA-256: ([a-f0-9]{64})\z')
    if (-not $sourceMatch.Success) {
        if ($RequireIdentity) {
            if ([string]::IsNullOrEmpty($comments)) {
                throw "The built program has no readable build information. Run a clean build and try again: $Path"
            }
            throw "The built program has invalid build information and could not be verified. Run a clean build and try again: $Path"
        }
        return $null
    }
    return $sourceMatch.Groups[1].Value
}

function Invoke-Windows7ImportAudit {
    param([string] $ExecutablePath, [string] $SourceDirectory)

    $auditPath = Join-Path $SourceDirectory 'cmake\windows\check_win7_imports.py'
    $reportPath = Join-Path (Split-Path $ExecutablePath -Parent) 'Storyland.win7-imports.txt'
    $python = $null
    $pythonPrefix = @()
    $previousErrorAction = $ErrorActionPreference
    try {
        $ErrorActionPreference = 'Continue'
        foreach ($name in @('py.exe', 'python.exe', 'python3.exe')) {
            $candidate = Get-Command $name -ErrorAction SilentlyContinue
            if (-not $candidate) { continue }
            $prefix = @()
            if ($name -eq 'py.exe') { $prefix = @('-3') }
            & $candidate.Source @prefix -c 'import sys; sys.exit(0 if sys.version_info >= (3, 7) else 1)' 2>&1 | Out-Null
            if ($LASTEXITCODE -eq 0) {
                $python = $candidate.Source
                $pythonPrefix = $prefix
                break
            }
        }
        if (-not $python -or -not (Test-Path -LiteralPath $auditPath -PathType Leaf)) {
            $message = 'Windows 7 compatibility check was not run: Python 3 or the audit script is unavailable. The build is not verified on Windows 7.'
            Set-Content -LiteralPath $reportPath -Value $message -Encoding UTF8
            Write-Warning $message
            return @{ status = 'unavailable'; report = $reportPath }
        }

        # Static FFmpeg imports are present in the final EXE. Inspect it and
        # the shipped DLLs, including their delay-load imports.
        $binaryPaths = @($ExecutablePath)
        $binaryPaths += @(Get-ChildItem -LiteralPath (Split-Path $ExecutablePath -Parent) -Filter '*.dll' -File -Recurse |
            ForEach-Object { $_.FullName })
        $auditArguments = @($auditPath, '--strict') + $binaryPaths
        $auditOutput = @(& $python @pythonPrefix @auditArguments 2>&1)
        $auditExitCode = $LASTEXITCODE
        $auditOutput | ForEach-Object { $_.ToString() } | Set-Content -LiteralPath $reportPath -Encoding UTF8
        if ($auditExitCode -eq 0) {
            Write-Host 'Windows 7 compatibility check: no listed issues. This limited scan does not prove compatibility.'
            return @{ status = 'no_listed_issues'; report = $reportPath }
        }
        if ($auditExitCode -eq 1) {
            Write-Warning "The Windows 7 compatibility check found issues to review. See $reportPath."
            return @{ status = 'review'; report = $reportPath }
        }
        Write-Warning "The Windows 7 compatibility check failed; compatibility is not verified. See $reportPath."
        return @{ status = 'error'; report = $reportPath }
    }
    catch {
        $message = "The Windows 7 compatibility check could not finish: $($_.Exception.Message)"
        try { Set-Content -LiteralPath $reportPath -Value $message -Encoding UTF8 -ErrorAction Stop } catch { }
        Write-Warning $message
        return @{ status = 'error'; report = $reportPath }
    }
    finally {
        $ErrorActionPreference = $previousErrorAction
    }
}

function Get-VcpkgPackageVersion {
    param([string] $BuildDirectory, [string] $Package)

    try {
        $installedDirectory = Join-Path $BuildDirectory 'vcpkg_installed'
        $cachePath = Join-Path $BuildDirectory 'CMakeCache.txt'
        if (Test-Path -LiteralPath $cachePath -PathType Leaf) {
            foreach ($line in Get-Content -LiteralPath $cachePath -Encoding UTF8) {
                if ($line -match '^VCPKG_INSTALLED_DIR(?::[^=]+)?=(.+)$') {
                    $installedDirectory = $Matches[1]
                    break
                }
            }
        }
        $statusPath = Join-Path $installedDirectory 'vcpkg\status'
        if (-not (Test-Path -LiteralPath $statusPath -PathType Leaf)) { return 'unavailable' }
        foreach ($section in [regex]::Split((Get-Content -LiteralPath $statusPath -Raw -Encoding UTF8), '(?:\r?\n){2,}')) {
            if ($section -notmatch '(?m)^Package:\s*(.+)\s*$' -or $Matches[1].Trim() -ne $Package) { continue }
            if ($section -notmatch '(?m)^Architecture:\s*(.+)\s*$' -or
                $Matches[1].Trim() -ne 'x64-windows-win7-static') { continue }
            if ($section -match '(?m)^Version:\s*(.+)\s*$') { return $Matches[1].Trim() }
        }
        return 'unavailable'
    }
    catch {
        return 'unavailable'
    }
}

try {
    [System.IO.Directory]::CreateDirectory($buildDirectory) | Out-Null
    try {
        $buildLock = [System.IO.File]::Open(
            (Join-Path $buildDirectory 'storyland-build.lock'),
            [System.IO.FileMode]::OpenOrCreate, [System.IO.FileAccess]::ReadWrite,
            [System.IO.FileShare]::None)
    }
    catch [System.IO.IOException] {
        throw "Another build is already using $buildDirectory. Close that build before starting this launcher again."
    }
    Start-Transcript -LiteralPath $logPath -Force | Out-Null
    $transcriptStarted = $true
    Write-Host '============================================================'
    Write-Host 'Building Storyland for Windows'
    Write-Host '============================================================'
    Write-Host "Source folder: $sourceDirectory"
    Write-Host "Build folder: $buildDirectory"

    $visualStudioDirectory = $null
    $vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
    if (Test-Path -LiteralPath $vswhere) {
        $visualStudioDirectory = & $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
        if ($visualStudioDirectory) {
            $visualStudioDirectory = ([string] $visualStudioDirectory).Trim()
        }
    }

    $cmake = $null
    $cmakeCommand = Get-Command cmake.exe -ErrorAction SilentlyContinue
    if ($cmakeCommand) { $cmake = $cmakeCommand.Source }
    if (-not $cmake -and $visualStudioDirectory) {
        $cmake = Find-ExistingFile -Candidates @(
            (Join-Path $visualStudioDirectory 'Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe')
        )
    }
    if (-not $cmake) {
        $cmake = Find-ExistingFile -Candidates @(
            (Join-Path $env:ProgramFiles 'CMake\bin\cmake.exe')
        )
    }
    if (-not $cmake) {
        throw 'CMake 3.20 or newer was not found. Install CMake or the C++ CMake tools component in Visual Studio Installer.'
    }
    $cmakeVersionText = & $cmake --version
    if ($LASTEXITCODE -ne 0) { throw 'CMake could not start.' }
    $cmakeVersionMatch = [regex]::Match(($cmakeVersionText -join "`n"), 'cmake version (\d+\.\d+\.\d+)')
    if (-not $cmakeVersionMatch.Success -or [version]$cmakeVersionMatch.Groups[1].Value -lt [version]'3.20.0') {
        throw 'CMake 3.20 or newer is required.'
    }

    # Do not reuse a build folder configured for a different project, generator, or triplet.
    # The old folder remains untouched; the user can move it aside if needed.
    $currentCache = Join-Path $buildDirectory 'CMakeCache.txt'
    if (Test-Path -LiteralPath $currentCache -PathType Leaf) {
        foreach ($cacheLine in Get-Content -LiteralPath $currentCache -Encoding UTF8) {
            if ($cacheLine -match '^VCPKG_TARGET_TRIPLET:[^=]+=(.+)$' -and
                $Matches[1].Trim() -ne 'x64-windows-win7-static') {
                throw "The build-msvc folder was set up for a different Windows build. Move or rename that folder, then run build_msvc.bat again. Its files will not be deleted."
            }
            if ($cacheLine -match '^CMAKE_GENERATOR:[^=]+=(.+)$' -and
                $Matches[1].Trim() -ne 'Visual Studio 17 2022') {
                throw "The build-msvc folder was set up with a different build tool. Move or rename that folder, then run build_msvc.bat again. Its files will not be deleted."
            }
            if ($cacheLine -match '^CMAKE_HOME_DIRECTORY:[^=]+=(.+)$') {
                $cacheSource = [System.IO.Path]::GetFullPath($Matches[1].Trim()).Replace('/', '\').TrimEnd('\')
                $currentSource = [System.IO.Path]::GetFullPath($sourceDirectory).Replace('/', '\').TrimEnd('\')
                if (-not [string]::Equals($cacheSource, $currentSource, [System.StringComparison]::OrdinalIgnoreCase)) {
                    throw "The build-msvc folder belongs to a different source folder. Move or rename build-msvc, then run build_msvc.bat again. Its files will not be deleted."
                }
            }
        }
    }

    $vcpkgCandidates = @()
    foreach ($previousBuild in @('build-msvc', 'build-msvc-win7', 'build-portable', 'build')) {
        $previousCache = Join-Path $sourceDirectory "$previousBuild\CMakeCache.txt"
        if (Test-Path -LiteralPath $previousCache -PathType Leaf) {
            foreach ($cacheLine in Get-Content -LiteralPath $previousCache -Encoding UTF8) {
                if ($cacheLine -match '^CMAKE_TOOLCHAIN_FILE:[^=]+=(.+)$') {
                    $vcpkgCandidates += $Matches[1]
                }
            }
        }
    }
    if ($env:VCPKG_ROOT) {
        $vcpkgCandidates += Join-Path ($env:VCPKG_ROOT.Trim('"')) 'scripts\buildsystems\vcpkg.cmake'
    }
    $vcpkgCommand = Get-Command vcpkg.exe -ErrorAction SilentlyContinue
    if ($vcpkgCommand) {
        $vcpkgCandidates += Join-Path (Split-Path $vcpkgCommand.Source -Parent) 'scripts\buildsystems\vcpkg.cmake'
    }
    $vcpkgCandidates += Join-Path $sourceDirectory 'vcpkg\scripts\buildsystems\vcpkg.cmake'
    $vcpkgCandidates += Join-Path (Split-Path $sourceDirectory -Parent) 'vcpkg\scripts\buildsystems\vcpkg.cmake'
    if ($env:USERPROFILE) {
        $vcpkgCandidates += Join-Path $env:USERPROFILE 'vcpkg\scripts\buildsystems\vcpkg.cmake'
    }
    if ($visualStudioDirectory) {
        $vcpkgCandidates += Join-Path $visualStudioDirectory 'VC\vcpkg\scripts\buildsystems\vcpkg.cmake'
    }
    $toolchain = Find-ExistingFile -Candidates $vcpkgCandidates
    if (-not $toolchain) {
        throw 'vcpkg was not found. Set VCPKG_ROOT to your existing vcpkg folder, or place that folder beside Storyland. Then run build_msvc.bat again.'
    }
    $env:VCPKG_ROOT = Split-Path (Split-Path (Split-Path $toolchain -Parent) -Parent) -Parent
    Write-Host 'Checking the required libraries and building Storyland.'
    # Always reconfigure once at the beginning of each launch. When using
    # Visual Studio, disable its automatic regeneration during MSBuild;
    # otherwise nested CMake checks run vcpkg install repeatedly and can fail.
    $configureArguments = @(
        '-S', $sourceDirectory, '-B', $buildDirectory,
        '-G', 'Visual Studio 17 2022', '-A', 'x64',
        "-DCMAKE_TOOLCHAIN_FILE=$toolchain",
        '-DVCPKG_TARGET_TRIPLET=x64-windows-win7-static',
        "-DVCPKG_OVERLAY_TRIPLETS=$(Join-Path $sourceDirectory 'cmake\triplets')",
        '-DCMAKE_SUPPRESS_REGENERATION=ON'
    )
    Invoke-BuildCommand -Executable $cmake -CommandArguments $configureArguments

    $identityPath = Join-Path $buildDirectory "generated\storyland-build-$configuration.json"
    $executablePathFile = Join-Path $buildDirectory "generated\storyland-executable-$configuration.txt"
    if (-not (Test-Path -LiteralPath $identityPath -PathType Leaf) -or
        -not (Test-Path -LiteralPath $executablePathFile -PathType Leaf)) {
        throw 'Could not check the build files. Extract the complete source package and run this launcher again.'
    }
    $identity = Get-Content -LiteralPath $identityPath -Raw -Encoding UTF8 | ConvertFrom-Json
    $sourceId = [string] $identity.source_id
    if ($sourceId -notmatch '^[a-f0-9]{64}$' -or $identity.configuration -ne $configuration) {
        throw "The build information is invalid: $identityPath."
    }
    $executablePath = (Get-Content -LiteralPath $executablePathFile -Raw -Encoding UTF8).Trim()
    if (-not [System.IO.Path]::IsPathRooted($executablePath)) {
        throw 'CMake did not provide an absolute executable path.'
    }
    $executablePath = [System.IO.Path]::GetFullPath($executablePath)
    $verifiedReportPath = Join-Path (Split-Path $executablePath -Parent) 'Storyland.build.json'
    $previousSourceId = Get-ExecutableSourceId -Path $executablePath
    $previousExecutableHash = $null
    if (Test-Path -LiteralPath $executablePath -PathType Leaf) {
        $previousExecutableHash = (Get-FileHash -LiteralPath $executablePath -Algorithm SHA256).Hash
    }
    if (Test-Path -LiteralPath $verifiedReportPath -PathType Leaf) {
        Remove-Item -LiteralPath $verifiedReportPath -Force
    }
    Write-Host "Version: $($identity.version)"
    Write-Host "Executable: $executablePath"
    if ($previousSourceId -eq $sourceId) {
        Write-Host 'Checking the existing build.'
    }
    else {
        Write-Host 'Building the current source files.'
    }

    # Compile one project at a time to avoid exhausting RAM during the
    # unusually large Storyland translation units. Allow an explicit override.
    $buildWorkers = 1
    if ($env:STORYLAND_BUILD_WORKERS) {
        $requestedWorkers = 0
        if (-not [int]::TryParse($env:STORYLAND_BUILD_WORKERS, [ref] $requestedWorkers) -or $requestedWorkers -lt 1) {
            throw 'STORYLAND_BUILD_WORKERS must be a positive integer.'
        }
        $buildWorkers = $requestedWorkers
    }
    Write-Host "Building with $buildWorkers job(s)."
    $buildArguments = @(
        '--build', $buildDirectory, '--config', $configuration, '--parallel', "$buildWorkers"
    )
    if ($env:STORYLAND_CLEAN_BUILD -eq '1') {
        Write-Host 'Starting a clean build.'
        $buildArguments += '--clean-first'
    }
    Invoke-BuildCommand -Executable $cmake -CommandArguments $buildArguments
    Invoke-BuildCommand -Executable $cmake -CommandArguments @(
        "-DSTORYLAND_SOURCE_ROOT=$sourceDirectory",
        "-DSTORYLAND_EXPECTED_SOURCE_ID=$sourceId",
        '-P', (Join-Path $sourceDirectory 'cmake\StorylandBuildIdentity.cmake')
    )
    if (-not (Test-Path -LiteralPath $executablePath -PathType Leaf)) {
        throw "The build finished without producing $executablePath."
    }
    $compiledSourceId = Get-ExecutableSourceId -Path $executablePath -RequireIdentity
    if ($compiledSourceId -ne $sourceId) {
        throw "The built program does not match these source files: $executablePath. Run a clean build and try again. Expected: $sourceId; found: $compiledSourceId."
    }
    $executable = Get-Item -LiteralPath $executablePath
    $executableHash = (Get-FileHash -LiteralPath $executablePath -Algorithm SHA256).Hash
    $windows7ImportAudit = Invoke-Windows7ImportAudit -ExecutablePath $executablePath -SourceDirectory $sourceDirectory
    $ffmpegVersion = Get-VcpkgPackageVersion -BuildDirectory $buildDirectory -Package 'ffmpeg'
    [ordered] @{
        version = [string] $identity.version
        source_id = $sourceId
        source_id_short = [string] $identity.source_id_short
        build_input_count = [int] $identity.build_input_count
        configuration = $configuration
        source_folder = $sourceDirectory
        build_folder = $buildDirectory
        executable = $executablePath
        executable_sha256 = $executableHash.ToLowerInvariant()
        executable_modified_utc = $executable.LastWriteTimeUtc.ToString('o')
        verified_utc = [DateTime]::UtcNow.ToString('o')
        windows7_import_audit = $windows7ImportAudit.status
        windows7_import_audit_report = $windows7ImportAudit.report
        ffmpeg_package_version = $ffmpegVersion
    } | ConvertTo-Json | Set-Content -LiteralPath $verifiedReportPath -Encoding UTF8
    if ($previousSourceId -eq $sourceId -and $previousExecutableHash -eq $executableHash) {
        Write-Host 'Storyland is already up to date.'
    }
    else {
        Write-Host "Storyland $($identity.version) was built successfully."
    }
    Write-Host "Run this executable: $executablePath"
    Write-Host "Build details: $verifiedReportPath"
    Write-Host 'OpenGL is the default renderer. Optional DirectX: Storyland.exe --renderer=directx'
    $buildExitCode = 0
}
catch {
    Write-Host ''
    Write-Host "ERROR: $($_.Exception.Message)" -ForegroundColor Red
}
finally {
    try {
        if ($transcriptStarted) { Stop-Transcript | Out-Null }
    }
    finally {
        if ($buildLock) { $buildLock.Dispose() }
    }
}
exit $buildExitCode
