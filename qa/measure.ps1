param(
    [Parameter(Mandatory=$true)][string]$Exe,
    [ValidateSet('Smoke','Window','Tray','Game')][string]$Mode='Smoke'
)
$ErrorActionPreference='Stop'
$path=(Resolve-Path -LiteralPath $Exe).Path
if (Get-Process -Name GameShift -ErrorAction SilentlyContinue) { throw 'Закройте предыдущий экземпляр GameShift' }
$timer=[Diagnostics.Stopwatch]::StartNew()
$process=Start-Process -FilePath $path -PassThru
try {
    if (!$process.WaitForInputIdle(15000)) { throw 'Окно не готово за 15 секунд' }
    $process.Refresh()
    if (!$process.MainWindowHandle -or !$process.Responding) { throw 'Главное окно недоступно' }
    $startup=$timer.ElapsedMilliseconds
    if ($Mode -eq 'Tray') {
        Add-Type 'using System; using System.Runtime.InteropServices; public class TrayTest { [DllImport("user32.dll")] public static extern bool ShowWindowAsync(IntPtr hwnd,int cmd); }'
        [void][TrayTest]::ShowWindowAsync($process.MainWindowHandle,6)
    }
    $seconds=@{Smoke=3;Window=300;Tray=300;Game=900}[$Mode]
    if ($Mode -eq 'Game') {
        Write-Host 'Запустите тестовую игру и включите профиль GameShift'
        [void](Read-Host 'Нажмите Enter после прогрева')
    }
    if ($Mode -ne 'Smoke') {Start-Sleep -Seconds 30}
    $process.Refresh()
    $start=$process.TotalProcessorTime.TotalSeconds
    $clock=[Diagnostics.Stopwatch]::StartNew()
    $samples=@()
    while ($clock.Elapsed.TotalSeconds -lt $seconds) {
        Start-Sleep -Seconds 1
        $process.Refresh()
        if ($process.HasExited) {throw 'Приложение неожиданно завершилось'}
        if ($Mode -ne 'Smoke') {
            $values=Get-CimInstance Win32_PerfFormattedData_PerfProc_Process -Filter "IDProcess=$($process.Id)"
            if ($null -eq $values.WorkingSetPrivate) {throw 'Частная рабочая память недоступна'}
            $samples+=$values.WorkingSetPrivate/1MB
        }
    }
    $cpu=100*($process.TotalProcessorTime.TotalSeconds-$start)/$clock.Elapsed.TotalSeconds/[Environment]::ProcessorCount
    [pscustomobject]@{
        Mode=$Mode
        Seconds=$clock.Elapsed.TotalSeconds
        StartupMs=$startup
        CpuPercent=$cpu
        PrivateMiB=($samples|Measure-Object -Average).Average
        PeakPrivateMiB=($samples|Measure-Object -Maximum).Maximum
        SizeBytes=(Get-Item -LiteralPath $path).Length
    } | ConvertTo-Json
} finally {
    $process.Refresh()
    if (!$process.HasExited) {
        if ($Mode -eq 'Tray') {Write-Host 'Откройте GameShift из трея и закройте окно'}
        elseif (!$process.CloseMainWindow() -or !$process.WaitForExit(15000)) {throw 'Не удалось штатно закрыть приложение'}
    }
}
if ($Mode -ne 'Tray' -and $process.ExitCode -ne 0) {throw 'Приложение вернуло код ошибки'}