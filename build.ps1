# Build SQ-10 on Windows and install the VST3 for Cubase.
#   build.cmd            pull main, build, test, install the VST3 and the standalone app (Start menu: SQ-10)
#   build.cmd -Setup     one-time (asks for admin): make the install folder writable for you
#   build.cmd -NoPull    build the code as it is on disk
#   build.cmd -NoTests   skip the tests
#   build.cmd -NoInstall build and test only
#   build.cmd -Auto      switch on automatic builds: every 5 minutes, when main has changed and Cubase is closed
#   build.cmd -AutoOff   switch automatic builds off
[CmdletBinding()]
param([switch]$Setup, [switch]$NoPull, [switch]$NoTests, [switch]$NoInstall, [switch]$Auto, [switch]$AutoOff)

$ErrorActionPreference = 'Stop'
$product  = 'SQ-10'
$repo     = $PSScriptRoot
$vst3Root = Join-Path $env:CommonProgramFiles 'VST3'
$dest     = Join-Path $vst3Root $product
$built    = Join-Path $repo "build\SQ10_artefacts\Release\VST3\$product.vst3"

function Step($text) { Write-Host "`n== $text" -ForegroundColor Cyan }
function Fail($text) { Write-Host "`nFAILED: $text" -ForegroundColor Red; exit 1 }

if ($Setup) {
    # Runs elevated: create the folder, give this user modify rights, remove a hand-copied install.
    $cmd = "New-Item -ItemType Directory -Force '$dest' | Out-Null; " +
           "icacls '$dest' /grant '${env:USERDOMAIN}\${env:USERNAME}:(OI)(CI)M' | Out-Null; " +
           "if (Test-Path '$vst3Root\$product.vst3') { Remove-Item -Recurse -Force '$vst3Root\$product.vst3' }"
    Start-Process powershell -Verb RunAs -Wait -ArgumentList '-NoProfile', '-Command', $cmd
    if (Test-Path $dest) { Write-Host "Install folder ready: $dest" -ForegroundColor Green }
    else { Fail "setup did not create $dest" }
    exit 0
}

$taskName = "$product auto build"
if ($AutoOff) {
    Unregister-ScheduledTask -TaskName $taskName -Confirm:$false -ErrorAction SilentlyContinue
    Write-Host 'Automatic builds are off.' -ForegroundColor Green
    exit 0
}
if ($Auto) {
    if (-not (Test-Path $dest)) { Fail "install folder missing. Run '.\build.cmd -Setup' once first." }
    $action   = New-ScheduledTaskAction -Execute 'wscript.exe' -Argument "`"$repo\auto-build.vbs`"" -WorkingDirectory $repo
    $trigger  = New-ScheduledTaskTrigger -Once -At (Get-Date).AddMinutes(1) -RepetitionInterval (New-TimeSpan -Minutes 5)
    $settings = New-ScheduledTaskSettingsSet -AllowStartIfOnBatteries -DontStopIfGoingOnBatteries -StartWhenAvailable `
                    -MultipleInstances IgnoreNew -ExecutionTimeLimit (New-TimeSpan -Hours 1)
    Register-ScheduledTask -TaskName $taskName -Action $action -Trigger $trigger -Settings $settings -Force | Out-Null
    Write-Host "Automatic builds are on: every 5 minutes this PC checks main and, when Cubase is closed, builds, tests and installs." -ForegroundColor Green
    Write-Host "Log: $repo\build\auto-build.log    Switch off: .\build.cmd -AutoOff"
    exit 0
}

# CMake: the one on PATH, else the copy that comes with Visual Studio / Build Tools, else C:\Program Files\CMake.
if (-not (Get-Command cmake -ErrorAction SilentlyContinue)) {
    $vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
    if (Test-Path $vswhere) {
        $vs = & $vswhere -latest -products * -property installationPath
        $bin = Join-Path "$vs" 'Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin'
        if (Test-Path $bin) { $env:PATH = "$bin;$env:PATH" }
    }
}
$cmakeDefault = Join-Path $env:ProgramFiles 'CMake\bin'
if (-not (Get-Command cmake -ErrorAction SilentlyContinue) -and (Test-Path $cmakeDefault)) { $env:PATH = "$cmakeDefault;$env:PATH" }
foreach ($tool in 'git', 'cmake') {
    if (-not (Get-Command $tool -ErrorAction SilentlyContinue)) { Fail "$tool not found. See 'Build' in README.md." }
}
if (-not $NoInstall -and -not (Test-Path $dest)) { Fail "install folder missing. Run '.\build.cmd -Setup' once first." }

Set-Location $repo

# The manual and the automatic build share build\: one at a time. The automatic build already holds
# the lock when it starts this script (it says so in SQ10_AUTOBUILD).
$mutex = $null
if (-not $env:SQ10_AUTOBUILD) {
    $mutex = New-Object System.Threading.Mutex($false, 'SQ10AutoBuild')
    if (-not $mutex.WaitOne(0)) { Fail 'another SQ-10 build is running (the automatic build?). Try again in a few minutes.' }
}
try {
    if (-not $NoPull) {
        Step 'Get latest main'
        git pull --ff-only
        if ($LASTEXITCODE) { Fail 'git pull (local changes or not on main?)' }
    }

    Step 'Build'
    # Configure every time: it picks up changed files in data\ and puts the current commit in the About box.
    cmake -B build -A x64 -DSQ10_BUILD_PLUGIN=ON
    if ($LASTEXITCODE) { Fail 'configure' }
    cmake --build build --config Release --parallel
    if ($LASTEXITCODE) {
        # The linker sometimes finds the fresh .vst3 still held open (LNK1104): once more before giving up.
        Write-Host 'Build failed; trying once more.' -ForegroundColor Yellow
        Start-Sleep -Seconds 5
        cmake --build build --config Release --parallel
        if ($LASTEXITCODE) { Fail 'build' }
    }

    if (-not $NoTests) {
        Step 'Tests'
        ctest --test-dir build -C Release --output-on-failure
        if ($LASTEXITCODE) { Fail 'tests' }
        $pluginval = if ($env:PLUGINVAL) { $env:PLUGINVAL } else { Join-Path (Split-Path $repo -Parent) 'tools\pluginval\pluginval.exe' }
        if (Test-Path $pluginval) {
            Step 'pluginval'
            # pluginval is a windowed program: wait for it, and read its verdict from the exit code
            $logs = Join-Path $repo 'build\pluginval'
            $run = Start-Process $pluginval -Wait -PassThru -WindowStyle Hidden -ArgumentList '--strictness-level', '10', '--validate-in-process',
                       '--timeout-ms', '600000', '--output-dir', "`"$logs`"", '--validate', "`"$built`""
            if ($run.ExitCode) {
                Get-ChildItem $logs -Filter *.txt -ErrorAction SilentlyContinue | Sort-Object LastWriteTime | Select-Object -Last 1 |
                    ForEach-Object { Get-Content $_.FullName | Select-String '!!!|FAILED' | Select-Object -First 10 }
                Fail 'pluginval'
            }
            Write-Host 'pluginval: passed at strictness 10'
        }
    }

    $commit = git describe --always --dirty
    if ($NoInstall) { Write-Host "`nBuilt SQ-10 ($commit); not installed (-NoInstall)." -ForegroundColor Green; exit 0 }

    Step 'Install'
    if (Get-Process -Name 'Cubase*' -ErrorAction SilentlyContinue) {
        Fail 'Cubase is running and locks the plugin. Close it and run .\build.cmd -NoPull.'
    }
    if (-not (Test-Path $built)) { Fail "the build did not produce $built" }
    $target = Join-Path $dest "$product.vst3"
    $binary = Join-Path $target "Contents\x86_64-win\$product.vst3"
    if (Test-Path $binary) {
        # A host that has the plugin loaded keeps the file open: find out before anything is removed.
        try { $lock = [System.IO.File]::Open($binary, 'Open', 'ReadWrite', 'None'); $lock.Close() }
        catch { Fail 'the installed plugin is in use. Is a host holding it? Close it and run .\build.cmd -NoPull.' }
    }
    try {
        if (Test-Path $target) { Remove-Item -Recurse -Force $target -ErrorAction Stop }
        Copy-Item -Recurse $built $target -ErrorAction Stop
    } catch { Fail "install: $_" }
    # What is installed now, for the automatic build (only when it is exactly a commit).
    if ($commit -notmatch 'dirty') { Set-Content (Join-Path $repo 'build\auto-build.installed') (git rev-parse HEAD).Trim() }
    Remove-Item (Join-Path $repo 'build\auto-build.failed') -ErrorAction SilentlyContinue
    Write-Host "`nInstalled SQ-10 ($commit) to $target" -ForegroundColor Green

    # The standalone app: for this user only (no admin needed), with a Start menu entry.
    $app      = Join-Path $repo "build\SQ10_artefacts\Release\Standalone\$product.exe"
    $appDir   = Join-Path $env:LOCALAPPDATA "Programs\$product"
    $appExe   = Join-Path $appDir "$product.exe"
    $shortcut = Join-Path ([Environment]::GetFolderPath('Programs')) "$product.lnk"
    if (-not (Test-Path $app)) { Fail "the build did not produce $app" }
    if (Get-Process -Name $product -ErrorAction SilentlyContinue) {
        Write-Host "The SQ-10 app is open, so it was not updated. Close it and run .\build.cmd -NoPull." -ForegroundColor Yellow
    } else {
        try {
            New-Item -ItemType Directory -Force $appDir | Out-Null
            Copy-Item -Force $app $appExe -ErrorAction Stop
            $link = (New-Object -ComObject WScript.Shell).CreateShortcut($shortcut)
            $link.TargetPath = $appExe; $link.WorkingDirectory = $appDir; $link.Description = 'SQ-10 analog sequencer (Contenu)'
            $link.Save()
        } catch { Fail "standalone install: $_" }
        Write-Host "Installed the SQ-10 app to $appExe (Start menu: SQ-10)" -ForegroundColor Green
    }
} finally {
    if ($mutex) { $mutex.ReleaseMutex() }
}
