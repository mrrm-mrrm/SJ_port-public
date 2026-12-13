# [DR-1.0.1 #43] [DR-1.0.1 #60] [DR-1.0.1 #379]
<#
.SYNOPSIS
Runs every sjport_probe mode and sjport on one host for TA-1.0.1.1 §10 T-2.7, and the probe's
sound mode for TA-1.0.1.12 §8 row T-4.3, and records what host_check.py summary judges (coding
plans CP_43 D-7, D-8, D-13; CP_379 D-12).

.DESCRIPTION
The binaries sit beside this script (tmp/host_check/package/, made by host_check.py prepare), with
nukedopl3.dll and the four original files the sound run reads in game\ (#379). The runs, in
order, with their timeouts: window (700 palette steps, 60 s), input-auto (120 s), clock (about 62
s, 180 s), fade (4 cycles, 120 s), modules (4 entries, 60 s), sound (song 5 through the device,
about 53 s, 120 s; SJPORT_GAME_DIR names game\ beside this script) and sjport (30 s); a pass takes
about 5 minutes with the self-test. Into <Out>\<Label> (removed first) it writes:
  env.tsv       label, date, OS, WMI's CPU name and maximum clock (cpu_mhz_max), logical
                processors, RAM, each video controller with its resolution and refresh, capped,
                headless; with -Capped also the cap (cap_percent, cpu_rate) and cap_error; then
                the power rows: expect_proc_max (-ExpectProcMax), proc_max_ac and proc_max_dc (the
                power plan's Maximum processor state plugged in and on battery, read from
                powercfg.txt), ac_line_status (GetSystemPowerStatus: 0 on battery, 1 plugged in,
                255 unknown, or error) and, when the power check stops the script, stop_reason
  powercfg.txt  powercfg /q SCHEME_CURRENT SUB_PROCESSOR PROCTHROTTLEMAX, raw. Its last two 0x
                values are the AC and DC indexes (the labels are localized, the order is not); a
                value outside 0-100, or fewer than two, is unknown
  selftest.tsv  exit_code (cmd /c exit 3), timeout (a 30-s sleeper under a 2-s timeout),
                cal_uncapped (a 3-s spin child's own CPU share and the longest gap between its
                spin iterations) and cal_work (a child's fixed loop of $WorkIterations integer
                steps: its own CPU and wall time, its share, and the cores' best clock while it
                runs, best effort), all uncapped; with -Capped also cal_capped (the spin under
                the cap)
  runs.tsv      run, exit, wall ms, CPU ms (TotalProcessorTime), timed out, capped; each run's
                --out folder <run>\ with probe.tsv, stdout.txt and stderr.txt
  done.txt      last, when everything ran ("done" on the console too)

The power check comes before the countdown, the self-test and every run: on battery
(ac_line_status 0), or with a known proc_max_ac other than -ExpectProcMax (default 100; 30 for the
slowed pass, whose Maximum processor state the owner set to 30 % in Power Options), the script
writes stop_reason, prints "stopped: ..." and exits 3.

The CPU cap exists only with -Capped, an informational stress test (TA-1.0.1.1 §8 T-2.7, amended
after the rehearsal): a job object with JOB_OBJECT_CPU_RATE_CONTROL_ENABLE | HARD_CAP and
CpuRate = max(1, floor(CapPercent * 100 / logical processors)), CapPercent of ONE logical
processor, since CpuRate counts cycles per 10,000 of the whole system. window-uncapped runs
before the job; then the script assigns itself to it, so cal_capped and every later run are born
capped; the job closes with the script. Without -Capped no job exists and every run is uncapped.
-Headless sets SDL_VIDEO_DRIVER=dummy and (#379) SDL_AUDIO_DRIVER=dummy for every probe run;
without it both are removed, so the probe runs on the machine's own video driver and default audio
device, and the sound run's song plays through the speakers. sjport always runs with
SDL_VIDEO_DRIVER=nosuchdriver, so SDL cannot start and it exits 1 before start-up, which would
read this machine's GOG installation and create SJ_port_data beside sjport.exe (TA-1.0.1.2 §6,
AD-11). A run past its timeout is killed and recorded with exit 124. PowerShell measures; Python
judges.

Exit codes: 0 done; 3 stopped by the power check; 1 a script error (PowerShell's own), a
-ExpectProcMax outside 1-100 included.

.EXAMPLE
powershell -NoProfile -ExecutionPolicy Bypass -File tmp\host_check\package\run_host.ps1 -Out tmp\host_check\out -Label dev-laptop-59.9

.EXAMPLE
powershell -NoProfile -ExecutionPolicy Bypass -File tmp\host_check\package\run_host.ps1 -Out tmp\host_check\out -Label dev-laptop-59.9-cpu30 -ExpectProcMax 30

.EXAMPLE
powershell -NoProfile -ExecutionPolicy Bypass -File tmp\host_check\package\run_host.ps1 -Out tmp\host_check\out -Label stress-capped -Capped -CapPercent 25 -Headless
#>
param(
    [Parameter(Mandatory = $true)][string]$Out,
    [Parameter(Mandatory = $true)][string]$Label,
    [ValidateRange(1, 100)][int]$ExpectProcMax = 100,
    [switch]$Capped,
    [int]$CapPercent = 25,
    [switch]$Headless,
    [int]$StartDelay = 0
)

$ErrorActionPreference = 'Stop'
$Invariant = [Globalization.CultureInfo]::InvariantCulture
$Utf8 = New-Object System.Text.UTF8Encoding $false

Add-Type -TypeDefinition @'
using System;
using System.ComponentModel;
using System.Globalization;
using System.Runtime.InteropServices;

public static class SjportHostJob
{
    [StructLayout(LayoutKind.Sequential)]
    struct CpuRateControl
    {
        public uint ControlFlags;
        public uint CpuRate;
    }

    const int JobObjectCpuRateControlInformation = 15;
    const uint JOB_OBJECT_CPU_RATE_CONTROL_ENABLE = 0x1;
    const uint JOB_OBJECT_CPU_RATE_CONTROL_HARD_CAP = 0x4;

    [DllImport("kernel32.dll", SetLastError = true, CharSet = CharSet.Unicode)]
    static extern IntPtr CreateJobObjectW(IntPtr attributes, string name);

    [DllImport("kernel32.dll", SetLastError = true)]
    static extern bool SetInformationJobObject(IntPtr job, int infoClass, ref CpuRateControl info,
                                               uint length);

    [DllImport("kernel32.dll", SetLastError = true)]
    static extern bool AssignProcessToJobObject(IntPtr job, IntPtr process);

    [DllImport("kernel32.dll")]
    static extern IntPtr GetCurrentProcess();

    static IntPtr job = IntPtr.Zero;

    static string LastError(string what)
    {
        return what + ": " + new Win32Exception(Marshal.GetLastWin32Error()).Message;
    }

    // The job with its hard cap; "" or the error.
    public static string Create(uint cpuRate)
    {
        job = CreateJobObjectW(IntPtr.Zero, null);
        if (job == IntPtr.Zero) {
            return LastError("CreateJobObject");
        }
        CpuRateControl info = new CpuRateControl();
        info.ControlFlags = JOB_OBJECT_CPU_RATE_CONTROL_ENABLE | JOB_OBJECT_CPU_RATE_CONTROL_HARD_CAP;
        info.CpuRate = cpuRate;
        if (!SetInformationJobObject(job, JobObjectCpuRateControlInformation, ref info,
                                     (uint)Marshal.SizeOf(typeof(CpuRateControl)))) {
            return LastError("SetInformationJobObject");
        }
        return "";
    }

    // This process into the job, so every child it starts afterwards is in it; "" or the error.
    public static string Join()
    {
        if (job == IntPtr.Zero) {
            return "no job";
        }
        if (!AssignProcessToJobObject(job, GetCurrentProcess())) {
            return LastError("AssignProcessToJobObject");
        }
        return "";
    }
}

public static class SjportHostPower
{
    // SYSTEM_POWER_STATUS; public so that the fields only the call fills draw no warning.
    [StructLayout(LayoutKind.Sequential)]
    public struct SystemPowerStatus
    {
        public byte ACLineStatus;
        public byte BatteryFlag;
        public byte BatteryLifePercent;
        public byte SystemStatusFlag;
        public uint BatteryLifeTime;
        public uint BatteryFullLifeTime;
    }

    [DllImport("kernel32.dll", SetLastError = true)]
    static extern bool GetSystemPowerStatus(out SystemPowerStatus status);

    // ACLineStatus: "0" offline (on battery), "1" online, "255" unknown; or "error".
    public static string AcLineStatus()
    {
        SystemPowerStatus status;
        if (!GetSystemPowerStatus(out status)) {
            return "error";
        }
        return status.ACLineStatus.ToString(CultureInfo.InvariantCulture);
    }
}
'@

# ------------------------------------------------------------------------------------- helpers

function Format-Number([double]$Value, [string]$Format) {
    return $Value.ToString($Format, $Invariant)
}

function Write-Row([string]$Path, [string[]]$Fields) {
    [IO.File]::AppendAllText($Path, ($Fields -join "`t") + "`n", $Utf8)
}

# A command-line argument in double quotes (no path here ends with a backslash).
function Quote([string]$Text) {
    return '"' + $Text + '"'
}

# [DR-1.0.1 #60] Starts a child with its output redirected and read as it comes; a non-empty
# $Driver sets SDL_VIDEO_DRIVER to it, '' removes the variable (coding plan CP_60 D-12).
# SJPORT_PROBE_FAIL never reaches a run. [DR-1.0.1 #379] Likewise $Audio for SDL_AUDIO_DRIVER and
# $Game for SJPORT_GAME_DIR (coding plan CP_379 D-12); both '' when not given.
function Start-Child([string]$File, [string]$Arguments, [string]$Driver, [string]$Audio = '',
                     [string]$Game = '') {
    $psi = New-Object System.Diagnostics.ProcessStartInfo
    $psi.FileName = $File
    $psi.Arguments = $Arguments
    $psi.UseShellExecute = $false
    $psi.CreateNoWindow = $true
    $psi.RedirectStandardOutput = $true
    $psi.RedirectStandardError = $true
    $psi.StandardOutputEncoding = $Utf8
    $psi.StandardErrorEncoding = $Utf8
    $psi.WorkingDirectory = $PSScriptRoot
    $psi.EnvironmentVariables.Remove('SJPORT_PROBE_FAIL')
    if ($Driver -ne '') {
        $psi.EnvironmentVariables['SDL_VIDEO_DRIVER'] = $Driver
    } else {
        $psi.EnvironmentVariables.Remove('SDL_VIDEO_DRIVER')
    }
    # [DR-1.0.1 #379] D-12.
    if ($Audio -ne '') {
        $psi.EnvironmentVariables['SDL_AUDIO_DRIVER'] = $Audio
    } else {
        $psi.EnvironmentVariables.Remove('SDL_AUDIO_DRIVER')
    }
    if ($Game -ne '') {
        $psi.EnvironmentVariables['SJPORT_GAME_DIR'] = $Game
    } else {
        $psi.EnvironmentVariables.Remove('SJPORT_GAME_DIR')
    }
    $watch = [Diagnostics.Stopwatch]::StartNew()
    $p = [Diagnostics.Process]::Start($psi)
    # Cached at once: Windows PowerShell 5.1 otherwise loses ExitCode.
    $null = $p.Handle
    return @{
        Process = $p
        Watch   = $watch
        Out     = $p.StandardOutput.ReadToEndAsync()
        Err     = $p.StandardError.ReadToEndAsync()
    }
}

# Waits for a child up to $TimeoutSec, killing it then (exit 124); its exit, wall and CPU
# milliseconds, whether it timed out and whether it is still alive, and its output.
function Wait-Child($Child, [int]$TimeoutSec) {
    $p = $Child.Process
    $timedOut = $false
    if (-not $p.WaitForExit($TimeoutSec * 1000)) {
        $timedOut = $true
        try { $p.Kill() } catch { }
        $null = $p.WaitForExit(5000)
    }
    $wall = $Child.Watch.Elapsed.TotalMilliseconds
    $null = $Child.Out.Wait(5000)
    $null = $Child.Err.Wait(5000)
    $exit = 124
    $cpu = 0.0
    $alive = -not $p.HasExited
    if (-not $alive) {
        if (-not $timedOut) {
            $exit = $p.ExitCode
        }
        $cpu = $p.TotalProcessorTime.TotalMilliseconds
    }
    $stdout = ''
    $stderr = ''
    if ($Child.Out.IsCompleted) { $stdout = $Child.Out.Result }
    if ($Child.Err.IsCompleted) { $stderr = $Child.Err.Result }
    return @{
        Exit     = $exit
        WallMs   = [long][Math]::Round($wall)
        CpuMs    = [long][Math]::Round($cpu)
        TimedOut = $timedOut
        Alive    = $alive
        Stdout   = $stdout
        Stderr   = $stderr
    }
}

$PowerShellExe = Join-Path $PSHOME 'powershell.exe'
$CmdExe = Join-Path $env:SystemRoot 'System32\cmd.exe'
$PowercfgExe = Join-Path $env:SystemRoot 'System32\powercfg.exe'

# A 3-s spin in a child of its own: its CPU over the spin, the spin's wall time and the longest gap
# between two iterations (a hard cap stops the job for the rest of a scheduling interval).
$SpinScript = @'
$f = [Diagnostics.Stopwatch]::Frequency
$me = [Diagnostics.Process]::GetCurrentProcess()
$c0 = $me.TotalProcessorTime.TotalMilliseconds
$limit = [long](3 * $f)
$last = 0L
$gap = 0L
$sw = [Diagnostics.Stopwatch]::StartNew()
while ($true) {
    $t = $sw.ElapsedTicks
    if ($t - $last -gt $gap) { $gap = $t - $last }
    $last = $t
    if ($t -ge $limit) { break }
}
$wall = $sw.Elapsed.TotalMilliseconds
$me.Refresh()
$cpu = $me.TotalProcessorTime.TotalMilliseconds - $c0
$inv = [Globalization.CultureInfo]::InvariantCulture
[Console]::Out.WriteLine($cpu.ToString('F1', $inv) + ' ' + $wall.ToString('F1', $inv) + ' ' + ($gap * 1000.0 / $f).ToString('F2', $inv))
'@
$SpinEncoded = [Convert]::ToBase64String([Text.Encoding]::Unicode.GetBytes($SpinScript))

# cal_work (D-13): a fixed number of Lehmer steps on [long] in a child of its own, about 1 s of CPU
# at full speed on the development machine. The same constant in every pass, so that the slowed
# pass's CPU time against the baseline's is the slowdown (host_check.py's gate (f)).
$WorkIterations = 2000000
$WorkScript = @'
$n = [long]__ITERATIONS__
$me = [Diagnostics.Process]::GetCurrentProcess()
$c0 = $me.TotalProcessorTime.TotalMilliseconds
$sw = [Diagnostics.Stopwatch]::StartNew()
[long]$x = 1
for ([long]$i = 0; $i -lt $n; $i++) { $x = ($x * 48271) % 2147483647 }
$wall = $sw.Elapsed.TotalMilliseconds
$me.Refresh()
$cpu = $me.TotalProcessorTime.TotalMilliseconds - $c0
$inv = [Globalization.CultureInfo]::InvariantCulture
[Console]::Out.WriteLine($cpu.ToString('F1', $inv) + ' ' + $wall.ToString('F1', $inv) + ' ' + $x.ToString($inv))
'@
$WorkScript = $WorkScript.Replace('__ITERATIONS__', [string]$WorkIterations)
$WorkEncoded = [Convert]::ToBase64String([Text.Encoding]::Unicode.GetBytes($WorkScript))

function Write-Calibration([string]$Path, [string]$Name) {
    $c = Start-Child $PowerShellExe ('-NoProfile -NonInteractive -EncodedCommand ' + $SpinEncoded) ''
    $r = Wait-Child $c 120
    $fields = @($Name)
    $parts = ($r.Stdout.Trim() -split '\s+')
    if ($r.Exit -eq 0 -and $parts.Count -eq 3) {
        $cpu = [double]::Parse($parts[0], $Invariant)
        $wall = [double]::Parse($parts[1], $Invariant)
        $share = 0.0
        if ($wall -gt 0) { $share = $cpu / $wall }
        $fields += @("share=$(Format-Number $share 'F4')", "cpu_ms=$(Format-Number $cpu 'F0')",
                     "wall_ms=$(Format-Number $wall 'F0')", "gap_ms=$($parts[2])")
    } else {
        $text = "exit $($r.Exit), output '$($r.Stdout.Trim())' '$($r.Stderr.Trim())'"
        $fields += @("error=" + ($text -replace '[\t\r\n]+', ' '))
    }
    Write-Row $Path $fields
    Write-Host ("{0}: {1}" -f $Name, ($fields[1..($fields.Count - 1)] -join ' '))
}

# The cores' best clock now in MHz: the maximum over the per-core instances of
# ProcessorFrequency x PercentProcessorPerformance / 100; -1 when the counters cannot be read.
function Get-CoreMhz {
    $best = 0.0
    try {
        $all = @(Get-CimInstance -ClassName Win32_PerfFormattedData_Counters_ProcessorInformation -ErrorAction Stop)
    } catch {
        return -1.0
    }
    foreach ($i in $all) {
        if ("$($i.Name)" -like '*_Total*') { continue }
        $mhz = [double]$i.ProcessorFrequency * [double]$i.PercentProcessorPerformance / 100.0
        if ($mhz -gt $best) { $best = $mhz }
    }
    return $best
}

# cal_work's row: iterations, the child's CPU and wall milliseconds over its loop, their share and
# cpu_mhz, sampled while the child runs (best effort, never gated: unknown on an error or 0).
function Write-Work([string]$Path) {
    $c = Start-Child $PowerShellExe ('-NoProfile -NonInteractive -EncodedCommand ' + $WorkEncoded) ''
    $mhz = 0.0
    $sampling = $true
    while ($sampling -and -not $c.Process.HasExited) {
        $m = Get-CoreMhz
        if ($m -lt 0) { $sampling = $false } elseif ($m -gt $mhz) { $mhz = $m }
        Start-Sleep -Milliseconds 200
    }
    $r = Wait-Child $c 300
    $fields = @('cal_work', "iterations=$WorkIterations")
    $parts = ($r.Stdout.Trim() -split '\s+')
    if ($r.Exit -eq 0 -and $parts.Count -eq 3) {
        $cpu = [double]::Parse($parts[0], $Invariant)
        $wall = [double]::Parse($parts[1], $Invariant)
        $share = 0.0
        if ($wall -gt 0) { $share = $cpu / $wall }
        $mhzText = 'unknown'
        if ($mhz -gt 0) { $mhzText = Format-Number $mhz 'F0' }
        $fields += @("cpu_ms=$(Format-Number $cpu 'F0')", "wall_ms=$(Format-Number $wall 'F0')",
                     "share=$(Format-Number $share 'F4')", "cpu_mhz=$mhzText")
    } else {
        $text = "exit $($r.Exit), output '$($r.Stdout.Trim())' '$($r.Stderr.Trim())'"
        $fields += @("error=" + ($text -replace '[\t\r\n]+', ' '))
    }
    Write-Row $Path $fields
    Write-Host ("cal_work: {0}" -f ($fields[1..($fields.Count - 1)] -join ' '))
}

# powercfg /q for the Maximum processor state, its output saved byte for byte into $Path (an error
# appended); the text, for Get-ProcMax.
function Save-Powercfg([string]$Path) {
    $bytes = New-Object byte[] 0
    try {
        $psi = New-Object System.Diagnostics.ProcessStartInfo
        $psi.FileName = $PowercfgExe
        $psi.Arguments = '/q SCHEME_CURRENT SUB_PROCESSOR PROCTHROTTLEMAX'
        $psi.UseShellExecute = $false
        $psi.CreateNoWindow = $true
        $psi.RedirectStandardOutput = $true
        $psi.RedirectStandardError = $true
        $p = [Diagnostics.Process]::Start($psi)
        $err = $p.StandardError.ReadToEndAsync()
        $buffer = New-Object IO.MemoryStream
        $p.StandardOutput.BaseStream.CopyTo($buffer)
        $null = $p.WaitForExit(30000)
        $null = $err.Wait(5000)
        $bytes = $buffer.ToArray()
        if ($err.IsCompleted -and $err.Result.Trim() -ne '') {
            $bytes = $bytes + $Utf8.GetBytes("powercfg error: $($err.Result.Trim())`n")
        }
    } catch {
        $bytes = $Utf8.GetBytes("powercfg failed: $($_.Exception.Message)`n")
    }
    [IO.File]::WriteAllBytes($Path, [byte[]]$bytes)
    return [Text.Encoding]::ASCII.GetString([byte[]]$bytes)
}

# The AC and DC indexes in powercfg /q's text: its last two 0x values, each 'unknown' outside 0-100,
# both 'unknown' when there are fewer than two (host_check.py parses the file by the same rule).
function Get-ProcMax([string]$Text) {
    $values = @()
    foreach ($m in [regex]::Matches($Text, '\b0x([0-9A-Fa-f]+)\b')) {
        $v = -1L
        try { $v = [Convert]::ToInt64($m.Groups[1].Value, 16) } catch { $v = -1L }
        $values += $v
    }
    if ($values.Count -lt 2) {
        return @('unknown', 'unknown')
    }
    $pair = @()
    foreach ($v in @($values[$values.Count - 2], $values[$values.Count - 1])) {
        if ($v -ge 0 -and $v -le 100) { $pair += "$v" } else { $pair += 'unknown' }
    }
    return $pair
}

# ------------------------------------------------------------------------------------- the runs

if (-not [IO.Path]::IsPathRooted($Out)) {
    $Out = Join-Path (Get-Location).ProviderPath $Out
}
$Out = [IO.Path]::GetFullPath($Out)
$Dir = Join-Path $Out $Label
if (Test-Path -LiteralPath $Dir) {
    Remove-Item -LiteralPath $Dir -Recurse -Force
}
$null = New-Item -ItemType Directory -Path $Dir -Force
$EnvTsv = Join-Path $Dir 'env.tsv'
$SelfTsv = Join-Path $Dir 'selftest.tsv'
$RunsTsv = Join-Path $Dir 'runs.tsv'
$PowercfgTxt = Join-Path $Dir 'powercfg.txt'
$Probe = Join-Path $PSScriptRoot 'sjport_probe.exe'
$Sjport = Join-Path $PSScriptRoot 'sjport.exe'

# The job and its cap first, only with -Capped, so env.tsv records any error.
$Logical = [Environment]::ProcessorCount
$CpuRate = [uint32]0
$CapError = ''
if ($Capped) {
    $CpuRate = [uint32][Math]::Max(1, [Math]::Floor($CapPercent * 100 / $Logical))
    $CapError = [SjportHostJob]::Create($CpuRate)
}

function Get-Wmi([string]$Class) {
    try { return @(Get-CimInstance -ClassName $Class -ErrorAction Stop) } catch { return @() }
}

$os = Get-Wmi 'Win32_OperatingSystem' | Select-Object -First 1
$cpu = Get-Wmi 'Win32_Processor' | Select-Object -First 1
$cs = Get-Wmi 'Win32_ComputerSystem' | Select-Object -First 1
Write-Row $EnvTsv @('label', $Label)
Write-Row $EnvTsv @('date', (Get-Date).ToString('yyyy-MM-ddTHH:mm:ss', $Invariant))
if ($os) { Write-Row $EnvTsv @('os', "$($os.Caption) $($os.Version)") } else { Write-Row $EnvTsv @('os', 'unknown') }
if ($cpu) { Write-Row $EnvTsv @('cpu', "$($cpu.Name)".Trim()) } else { Write-Row $EnvTsv @('cpu', 'unknown') }
if ($cpu -and $cpu.MaxClockSpeed) { Write-Row $EnvTsv @('cpu_mhz_max', "$($cpu.MaxClockSpeed)") } else { Write-Row $EnvTsv @('cpu_mhz_max', 'unknown') }
Write-Row $EnvTsv @('logical_processors', "$Logical")
if ($cs) {
    Write-Row $EnvTsv @('ram_mb', "$([long]($cs.TotalPhysicalMemory / 1MB))")
} else {
    Write-Row $EnvTsv @('ram_mb', 'unknown')
}
foreach ($v in (Get-Wmi 'Win32_VideoController')) {
    Write-Row $EnvTsv @('video', "$($v.Name)", "$($v.CurrentHorizontalResolution)x$($v.CurrentVerticalResolution)", "$($v.CurrentRefreshRate)")
}
if ($Capped) {
    Write-Row $EnvTsv @('cap_percent', "$CapPercent")
    Write-Row $EnvTsv @('cpu_rate', "$CpuRate")
}
Write-Row $EnvTsv @('capped', $(if ($Capped) { '1' } else { '0' }))
Write-Row $EnvTsv @('headless', $(if ($Headless) { '1' } else { '0' }))
if ($Capped) {
    if ($CapError -ne '') { Write-Row $EnvTsv @('cap_error', $CapError) } else { Write-Row $EnvTsv @('cap_error', 'none') }
}

# The power records (D-13).
$PowerText = Save-Powercfg $PowercfgTxt
$ProcMax = @(Get-ProcMax $PowerText)
$ProcMaxAc = $ProcMax[0]
$ProcMaxDc = $ProcMax[1]
$AcLine = [SjportHostPower]::AcLineStatus()
$Source = switch ($AcLine) { '0' { 'on battery' } '1' { 'plugged in' } '255' { 'unknown' } default { $AcLine } }
Write-Row $EnvTsv @('expect_proc_max', "$ExpectProcMax")
Write-Row $EnvTsv @('proc_max_ac', $ProcMaxAc)
Write-Row $EnvTsv @('proc_max_dc', $ProcMaxDc)
Write-Row $EnvTsv @('ac_line_status', $AcLine)

Write-Host "host check '$Label' into $Dir"
if ($Capped) {
    Write-Host "cap: $CapPercent % of one of $Logical logical processors (CpuRate $CpuRate)$(if ($CapError -ne '') { "; cap error: $CapError" })"
} else {
    Write-Host 'cap: none (uncapped)'
}
Write-Host "power: Maximum processor state $ProcMaxAc % plugged in, $ProcMaxDc % on battery (expected $ExpectProcMax %); power source $Source (ac_line_status $AcLine)"

# The stop rule: a forgotten setting costs seconds, not a pass.
$Reasons = @()
if ($AcLine -eq '0') {
    $Reasons += 'on battery (ac_line_status 0), expected plugged in: plug the machine in'
}
if ($ProcMaxAc -ne 'unknown' -and [int]$ProcMaxAc -ne $ExpectProcMax) {
    $Reasons += "Maximum processor state $ProcMaxAc % (plugged in), expected $ExpectProcMax % (-ExpectProcMax)"
}
if ($Reasons.Count -gt 0) {
    $Reason = $Reasons -join '; '
    Write-Row $EnvTsv @('stop_reason', $Reason)
    Write-Host "stopped: $Reason; see $PowercfgTxt"
    exit 3
}

for ($s = $StartDelay; $s -gt 0; $s--) {
    if ($s % 5 -eq 0 -or $s -le 3) { Write-Host "starting in $s s" }
    Start-Sleep -Seconds 1
}

# The self-test of this script's own machinery, uncapped.
$c = Start-Child $CmdExe '/c exit 3' ''
$r = Wait-Child $c 30
Write-Row $SelfTsv @('exit_code', "exit=$($r.Exit)")
Write-Host "exit_code: exit $($r.Exit)"
$c = Start-Child $PowerShellExe '-NoProfile -NonInteractive -Command Start-Sleep -Seconds 30' ''
$r = Wait-Child $c 2
Write-Row $SelfTsv @('timeout', "exit=$($r.Exit)", "elapsed_ms=$($r.WallMs)", "alive=$(if ($r.Alive) { 1 } else { 0 })")
Write-Host "timeout: exit $($r.Exit) after $($r.WallMs) ms, alive $($r.Alive)"
Write-Calibration $SelfTsv 'cal_uncapped'
Write-Work $SelfTsv

Write-Row $RunsTsv @('run', 'exit', 'wall_ms', 'cpu_ms', 'timed_out', 'capped')
$InJob = $false

# [DR-1.0.1 #379] $Audio and $Game pass to Start-Child (CP_379 D-12).
function Invoke-Run([string]$Name, [string]$File, [string[]]$Arguments, [int]$TimeoutSec, [string]$Driver,
                    [string]$Audio = '', [string]$Game = '') {
    $runDir = Join-Path $Dir $Name
    $null = New-Item -ItemType Directory -Path $runDir -Force
    $argText = $Arguments -join ' '
    if ($File -eq $Probe) {
        $argText = "$argText --out $(Quote $runDir)"
    }
    Write-Host "run $Name$(if ($script:InJob) { ' (capped)' }) ..."
    $c = Start-Child $File $argText $Driver $Audio $Game
    $r = Wait-Child $c $TimeoutSec
    [IO.File]::WriteAllText((Join-Path $runDir 'stdout.txt'), $r.Stdout, $Utf8)
    [IO.File]::WriteAllText((Join-Path $runDir 'stderr.txt'), $r.Stderr, $Utf8)
    Write-Row $RunsTsv @($Name, "$($r.Exit)", "$($r.WallMs)", "$($r.CpuMs)",
                         $(if ($r.TimedOut) { '1' } else { '0' }), $(if ($script:InJob) { '1' } else { '0' }))
    Write-Host ("  exit {0}, {1} ms, CPU {2} ms{3}" -f $r.Exit, $r.WallMs, $r.CpuMs, $(if ($r.TimedOut) { ', timed out' } else { '' }))
}

function Join-Job {
    if ($CapError -ne '') {
        Write-Host "not capped: $CapError"
        return
    }
    $e = [SjportHostJob]::Join()
    if ($e -ne '') {
        Write-Row $EnvTsv @('cap_error', $e)
        Write-Host "not capped: $e"
        return
    }
    $script:InJob = $true
}

# [DR-1.0.1 #60] The probe runs get dummy under -Headless, else the real driver; sjport always gets
# nosuchdriver, so it ends in app_start before start-up, which would read this machine's GOG
# installation and create SJ_port_data beside it (TA-1.0.1.2 §6, AD-11; coding plan CP_60 D-12).
# [DR-1.0.1 #379] The probe runs get audio dummy under -Headless, else the default device; the
# sound run, after modules, reads game\ beside this script (CP_379 D-12).
function Invoke-Runs {
    $d = $(if ($Headless) { 'dummy' } else { '' })
    $a = $(if ($Headless) { 'dummy' } else { '' })
    Invoke-Run 'window' $Probe @('window', '--frames', '700') 60 $d $a
    Invoke-Run 'input-auto' $Probe @('input', '--auto') 120 $d $a
    Invoke-Run 'clock' $Probe @('clock') 180 $d $a
    Invoke-Run 'fade' $Probe @('fade', '--frames', '4') 120 $d $a
    Invoke-Run 'modules' $Probe @('modules', '--frames', '4') 60 $d $a
    Invoke-Run 'sound' $Probe @('sound') 120 $d $a (Join-Path $PSScriptRoot 'game')
    Invoke-Run 'sjport' $Sjport @() 30 'nosuchdriver'
}

if ($Capped) {
    # [DR-1.0.1 #379] Audio as the other probe runs: dummy under -Headless (CP_379 D-12).
    Invoke-Run 'window-uncapped' $Probe @('window', '--frames', '700') 60 $(if ($Headless) { 'dummy' } else { '' }) $(if ($Headless) { 'dummy' } else { '' })
    Join-Job
    Write-Calibration $SelfTsv 'cal_capped'
}
Invoke-Runs

[IO.File]::WriteAllText((Join-Path $Dir 'done.txt'), "done $((Get-Date).ToString('yyyy-MM-ddTHH:mm:ss', $Invariant))`n", $Utf8)
Write-Host 'done'
