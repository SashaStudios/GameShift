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
    $stress=$null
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
    [DllImport("user32.dll")] public static extern int GetGuiResources(IntPtr process, int flag);
    [DllImport("user32.dll")] public static extern bool ShowWindowAsync(IntPtr h,int action);
    [DllImport("user32.dll")] public static extern bool IsIconic(IntPtr h);
    public static bool Visible(IntPtr h){return IsWindowVisible(h);}
    public static void Command(IntPtr h,int id) {
        IntPtr result;
        if(SendMessageTimeoutW(h,273,(IntPtr)id,GetDlgItem(h,id),2,6000,out result)==IntPtr.Zero)throw new Exception("Timeout "+id);
    }
    [DllImport("user32.dll")] public static extern bool PrintWindow(IntPtr h,IntPtr dc,uint flags);
    [DllImport("user32.dll")] public static extern bool MoveWindow(IntPtr h,int x,int y,int w,int height,bool repaint);
    [DllImport("user32.dll")] public static extern bool GetClientRect(IntPtr h,out Rect rect);
    [StructLayout(LayoutKind.Sequential)] public struct Rect { public int left,top,right,bottom; }
    public static void Dashboard(IntPtr h) {
        if (!IsWindowVisible(GetDlgItem(h,94)) || !IsWindowVisible(GetDlgItem(h,95)) || Read(GetDlgItem(h,94)).Length==0)
            throw new Exception("Dashboard");
        Command(h,94);
        if(!Read(GetDlgItem(h,91)).StartsWith(Read(GetDlgItem(h,106))) || IsWindowVisible(GetDlgItem(h,95)))
            throw new Exception("Profiles");
        Verify(h,0,3);
    }
    static string Read(IntPtr h) {
        var text=new StringBuilder(256);
        IntPtr result;
        if(h==IntPtr.Zero || ReadText(h,13,(IntPtr)256,text,2,4000,out result)==IntPtr.Zero)throw new Exception("WM_GETTEXT");
        return text.ToString();
    }
    public static void CheckConnections(IntPtr h){
        if(!Read(GetDlgItem(h,92)).Contains("TCP"))throw new Exception("TCP/UDP");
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
        $buttons=@(3,3,4,4,3,6,4,2,3,5)
        $hwnd=$process.MainWindowHandle
        if ($env:RUNNER_ENVIRONMENT -eq 'github-hosted') {
            Add-Type -AssemblyName System.Drawing
            function Save-GameShiftWindow([string]$name,[int]$width,[int]$height) {
                [void][GameShiftNavigation]::MoveWindow($hwnd,0,0,$width,$height,$true)
                Start-Sleep -Milliseconds 500
                $rect=[GameShiftNavigation+Rect]::new()
                if (![GameShiftNavigation]::GetClientRect($hwnd,[ref]$rect)) {throw 'Нет размеров окна'}
                $bitmap=[Drawing.Bitmap]::new($rect.right,$rect.bottom,[Drawing.Imaging.PixelFormat]::Format24bppRgb)
                try {
                    $graphics=[Drawing.Graphics]::FromImage($bitmap)
                    try {
                        $dc=$graphics.GetHdc()
                        try {
                            if (![GameShiftNavigation]::PrintWindow($hwnd,$dc,1)) {throw 'Окно не отрисовано'}
                        } finally { $graphics.ReleaseHdc($dc) }
                    } finally { $graphics.Dispose() }
                    $bitmap.Save((Join-Path $PWD $name),[Drawing.Imaging.ImageFormat]::Png)
                } finally { $bitmap.Dispose() }
            }
            [GameShiftNavigation]::Dashboard($hwnd)
            Save-GameShiftWindow 'GameShift-Dark.png' 1120 740
            [GameShiftNavigation]::Verify($hwnd,8,3)
            [GameShiftNavigation]::Command($hwnd,200)
            [GameShiftNavigation]::Verify($hwnd,0,3)
            Save-GameShiftWindow 'GameShift-Light.png' 970 590
            [GameShiftNavigation]::Verify($hwnd,8,3)
            [GameShiftNavigation]::Command($hwnd,200)
            [GameShiftNavigation]::Verify($hwnd,0,3)
            [void][GameShiftNavigation]::MoveWindow($hwnd,0,0,1120,740,$true)
        }
        $gdi=@()
        $handles=@()
        foreach ($round in 1..22) {
            foreach ($page in @(1,3,4,5,6,7,8,9,2,0)) {
                [GameShiftNavigation]::Verify($hwnd,$page,$buttons[$page])
                if ($page -eq 8) {[GameShiftNavigation]::Command($hwnd,200)}
                $pagesChecked++
            }
            $process.Refresh()
            $gdi+=[GameShiftNavigation]::GetGuiResources($process.Handle,0)
            $handles+=$process.HandleCount
        }
        if (($gdi[-1]-$gdi[1]) -gt 10) {throw "Растёт количество объектов GDI: $gdi"}
        [GameShiftNavigation]::Verify($hwnd,3,4)
        Start-Sleep -Milliseconds 2300
        [GameShiftNavigation]::Command($hwnd,203)
        Start-Sleep -Milliseconds 2600
        [GameShiftNavigation]::CheckConnections($hwnd)
        [GameShiftNavigation]::Verify($hwnd,0,3)
        $duplicate=Start-Process -FilePath $path -PassThru
        if (!$duplicate.WaitForExit(10000) -or $duplicate.ExitCode -ne 1) {throw 'Проверка второго экземпляра не прошла'}
        [void][GameShiftNavigation]::ShowWindowAsync($hwnd,6)
        Start-Sleep -Milliseconds 600
        $hidden=![GameShiftNavigation]::Visible($hwnd)
        if (!$hidden -and ![GameShiftNavigation]::IsIconic($hwnd)) {throw 'Окно не свёрнуто'}
        $process.Refresh()
        Start-Sleep -Seconds 30
        $process.Refresh()
        $cpuStart=$process.TotalProcessorTime.TotalSeconds
        $idle=[Diagnostics.Stopwatch]::StartNew()
        $ram=@()
        $privateSamples=@()
        while ($idle.Elapsed.TotalSeconds -lt 300) {
            Start-Sleep -Milliseconds 1000
            $process.Refresh()
            if ($process.HasExited) {throw 'Процесс завершился при сворачивании'}
            if ($hidden -eq [GameShiftNavigation]::Visible($hwnd)) {throw 'Изменилось состояние окна'}
            $ram+=$process.WorkingSet64/1MB
            if (($ram.Count % 5) -eq 1) {
                $privateValue=Get-CimInstance Win32_PerfFormattedData_PerfProc_Process -Filter "IDProcess=$($process.Id)"
                if ($null -eq $privateValue.WorkingSetPrivate) {throw 'Нет счётчика частной памяти'}
                $privateSamples+=$privateValue.WorkingSetPrivate/1MB
            }
        }
        $cpuIdle=100*($process.TotalProcessorTime.TotalSeconds-$cpuStart)/$idle.Elapsed.TotalSeconds/[Environment]::ProcessorCount
        $duration=$idle.Elapsed.TotalSeconds
        [void][GameShiftNavigation]::ShowWindowAsync($hwnd,9)
        Start-Sleep -Milliseconds 600
        if (![GameShiftNavigation]::Visible($hwnd) -or [GameShiftNavigation]::IsIconic($hwnd)) {throw 'Окно не восстановилось'}
        [GameShiftNavigation]::Verify($hwnd,0,$buttons[0])
        $stress=[ordered]@{
            PageVisits=$pagesChecked;ThemeChanges=$(if ($env:RUNNER_ENVIRONMENT -eq 'github-hosted') {24} else {22});DuplicateRejected=$true
            GdiBefore=$gdi[1];GdiAfter=$gdi[-1];HandlesBefore=$handles[1];HandlesAfter=$handles[-1]
            Hidden=$hidden;Restored=$true;IdleSeconds=$duration;IdleCpuPercent=$cpuIdle
            ConnectionsChecked=$true;PrivateSamples=$privateSamples.Count
            IdlePrivateMeanMiB=($privateSamples|Measure-Object -Average).Average
            IdlePrivatePeakMiB=($privateSamples|Measure-Object -Maximum).Maximum
            IdlePrivateStartMiB=$privateSamples[0];IdlePrivateEndMiB=$privateSamples[-1]
            IdleWorkingSetMiB=($ram|Measure-Object -Average).Average
        }
        $pagesChecked=10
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
    $report=[pscustomobject]@{
        Stress=$stress
        Mode=$Mode
        PagesChecked=$pagesChecked
        WorkingSetMiB=$process.WorkingSet64/1MB
        Seconds=$clock.Elapsed.TotalSeconds
        StartupMs=$startup
        CpuPercent=$cpu
        PrivateMiB=($samples|Measure-Object -Average).Average
        PeakPrivateMiB=($samples|Measure-Object -Maximum).Maximum
        SizeBytes=(Get-Item -LiteralPath $path).Length
    }
} finally {
    $process.Refresh()
    if (!$process.HasExited) {
        if ($Mode -eq 'Tray') {Write-Host 'Откройте GameShift из трея и закройте окно'}
        elseif (!$process.CloseMainWindow() -or !$process.WaitForExit(15000)) {throw 'Не удалось штатно закрыть приложение'}
    }
}
if ($Mode -ne 'Tray' -and $process.ExitCode -ne 0) {throw 'Приложение вернуло код ошибки'}
if ($stress) {
    foreach ($cycle in 1..4) {
        $again=Start-Process -FilePath $path -PassThru
        if (!$again.WaitForInputIdle(15000)) {throw 'Повторный запуск завис'}
        $again.Refresh()
        if (!$again.Responding -or !$again.CloseMainWindow() -or !$again.WaitForExit(15000) -or $again.ExitCode -ne 0) {throw "Не прошёл повторный запуск $cycle"}
    }
    $report.Stress['SuccessfulStarts']=5
}
$report | ConvertTo-Json -Depth 4
