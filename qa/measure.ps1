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
    $pagesChecked=0
    if ($Mode -eq 'Smoke' -and $env:GITHUB_ACTIONS -eq 'true') {
        Add-Type @'
using System;
using System.Runtime.InteropServices;
using System.Text;
public static class GameShiftNavigation {
    [DllImport("user32.dll")] static extern IntPtr GetDlgItem(IntPtr h, int id);
    [DllImport("user32.dll")] static extern bool IsWindowVisible(IntPtr h);
    [DllImport("user32.dll", CharSet=CharSet.Unicode)] static extern IntPtr SendMessageTimeoutW(IntPtr h, uint msg, IntPtr w, IntPtr l, uint flags, uint ms, out IntPtr result);
    [DllImport("user32.dll", CharSet=CharSet.Unicode, EntryPoint="SendMessageTimeoutW")] static extern IntPtr ReadText(IntPtr h, uint msg, IntPtr w, StringBuilder text, uint flags, uint ms, out IntPtr result);
    static string Read(IntPtr h) {
        var text=new StringBuilder(256);
        IntPtr result;
        if(h==IntPtr.Zero || ReadText(h,13,(IntPtr)256,text,2,4000,out result)==IntPtr.Zero)throw new Exception("WM_GETTEXT");
        return text.ToString();
    }
    public static void Verify(IntPtr h,int page,int expected) {
        IntPtr button=GetDlgItem(h,100+page), result;
        string name=Read(button);
        if(name.Length==0 || SendMessageTimeoutW(h,273,(IntPtr)(100+page),button,2,6000,out result)==IntPtr.Zero)throw new Exception("WM_COMMAND");
        if(!Read(GetDlgItem(h,91)).StartsWith(name) || Read(GetDlgItem(h,92)).Length==0)throw new Exception("Page "+page);
        for(int i=0;i<6;i++){
            var action=GetDlgItem(h,200+i);
            if(IsWindowVisible(action)!=(i<expected) || (i<expected && Read(action).Length==0))throw new Exception("Button "+page+"/"+i);
        }
    }
}
'@
        $buttons=@(3,3,4,3,3,6,4,2,3,5)
        foreach ($page in @(1,3,4,5,6,7,8,9,2,0)) {
            [GameShiftNavigation]::Verify($process.MainWindowHandle,$page,$buttons[$page])
            $pagesChecked++
        }
    }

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
        PagesChecked=$pagesChecked
        WorkingSetMiB=$process.WorkingSet64/1MB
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