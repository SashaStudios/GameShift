param(
    [Parameter(Mandatory=$true)][string]$Exe,
    [ValidateSet('Smoke','Gallery','Window','Tray','Game')][string]$Mode='Smoke'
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
    if ($Mode -in @('Smoke','Gallery') -and $env:GITHUB_ACTIONS -eq 'true') {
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
    [DllImport("user32.dll")] public static extern bool SetWindowPos(IntPtr h,IntPtr after,int x,int y,int width,int height,uint flags);
    [DllImport("user32.dll")] public static extern bool MoveWindow(IntPtr h,int x,int y,int w,int height,bool repaint);
    [DllImport("user32.dll")] public static extern bool GetClientRect(IntPtr h,out Rect rect);
    [StructLayout(LayoutKind.Sequential)] public struct Rect { public int left,top,right,bottom; }
    public static void Lab(IntPtr h) {
        Verify(h,5,6);
        if(!IsWindowVisible(GetDlgItem(h,130)) || IsWindowEnabled(GetDlgItem(h,202)) ||
            IsWindowEnabled(GetDlgItem(h,205)) || IsWindowEnabled(GetDlgItem(h,132)) ||
            IsWindowEnabled(GetDlgItem(h,133))) throw new Exception("Empty comparison");
        Command(h,131);
        if(!IsWindowVisible(GetDlgItem(h,150)) || IsWindowVisible(GetDlgItem(h,130)))throw new Exception("Details");
        Cards(h);
        Command(h,131);
        if(IsWindowVisible(GetDlgItem(h,150)) || !IsWindowVisible(GetDlgItem(h,130)))throw new Exception("Chart");
    }
    public static void BeginDiagnostic(IntPtr h) {
        Verify(h,4,4);
        if(!IsWindowVisible(GetDlgItem(h,140)) || IsWindowEnabled(GetDlgItem(h,142)))
            throw new Exception("Empty diagnostic state");
        Verify(h,0,4);
        Command(h,201);
        if(Read(GetDlgItem(h,200))!="Остановить" || IsWindowEnabled(GetDlgItem(h,201)))
            throw new Exception("Diagnostic start");
        Verify(h,5,6);
        Verify(h,4,4);
    }
    public static void WaitDiagnostic(IntPtr h) {
        for(int i=0;i<180 && Read(GetDlgItem(h,200))!="Проверить снова";i++)System.Threading.Thread.Sleep(250);
        if(!Read(GetDlgItem(h,92)).StartsWith("GameShift 1.0 RC1") || !IsWindowEnabled(GetDlgItem(h,142))
           || !IsWindowVisible(GetDlgItem(h,140)))throw new Exception("Diagnostic result");
    }
    public static void TestDiagnostic(IntPtr h) {
        string previous=Read(GetDlgItem(h,92));
        Command(h,142);
        if(!IsWindowVisible(GetDlgItem(h,92)) || IsWindowVisible(GetDlgItem(h,140)) ||
           Read(GetDlgItem(h,142))!="Сохранить TXT")throw new Exception("Preview");
        Command(h,151);
        Cards(h);
        Command(h,141);
        Command(h,200);
        if(IsWindowEnabled(GetDlgItem(h,142)))throw new Exception("Busy report");
        Command(h,200);
        WaitDiagnostic(h);
        if(Read(GetDlgItem(h,92))!=previous || !Read(GetDlgItem(h,140)).Contains("отменена"))
            throw new Exception("Previous result lost");
        Command(h,201);
        for(int i=0;i<240 && Read(GetDlgItem(h,92)).Contains("Идёт проверка");i++)System.Threading.Thread.Sleep(250);
        if(!IsWindowVisible(GetDlgItem(h,150)) || IsWindowEnabled(GetDlgItem(h,142)) ||
            Read(GetDlgItem(h,92)).Contains("Идёт проверка") || Read(GetDlgItem(h,92)).Contains("Не удалось"))
            throw new Exception("Hardware inventory");
        Cards(h);
        Command(h,141);
        if(Read(GetDlgItem(h,92))!=previous || !IsWindowVisible(GetDlgItem(h,140)))
            throw new Exception("Diagnostic state after inventory");
        Command(h,143);
        if(!IsWindowVisible(GetDlgItem(h,130)))throw new Exception("Performance link");
    }
    public static void ServicePlan(IntPtr h) {
        Command(h,203);
        if(!Read(GetDlgItem(h,91)).StartsWith("Игровые службы") || IsWindowEnabled(GetDlgItem(h,200)) ||
           IsWindowEnabled(GetDlgItem(h,202)) || !Read(GetDlgItem(h,160)).Contains("Поиск Windows"))
            throw new Exception("Unsafe service plan");
        Cards(h);
        Command(h,201);
        for(int i=160;i<=162;i++)
            if(!IsWindowVisible(GetDlgItem(h,i)) || Read(GetDlgItem(h,i)).Length==0)
                throw new Exception("Service row "+i);
        if(IsWindowEnabled(GetDlgItem(h,200)))throw new Exception("Selection changed after refresh");
    }
    public static void Cards(IntPtr h) {
        if(!IsWindowVisible(GetDlgItem(h,150)) || IsWindowVisible(GetDlgItem(h,92)) ||
           !IsWindowVisible(GetDlgItem(h,151)))throw new Exception("Missing cards");
        string before=Read(GetDlgItem(h,92));
        Command(h,151);
        if(IsWindowVisible(GetDlgItem(h,150)) || !IsWindowVisible(GetDlgItem(h,92)) ||
           Read(GetDlgItem(h,151))!="Карточки" || Read(GetDlgItem(h,92))!=before)throw new Exception("Text view");
        Command(h,151);
        if(!IsWindowVisible(GetDlgItem(h,150)) || IsWindowVisible(GetDlgItem(h,92)) ||
           Read(GetDlgItem(h,151))!="Текст")throw new Exception("Return to cards");
    }
    public static void WaitReport(IntPtr h) {
        for(int i=0;i<160 && Read(GetDlgItem(h,92)).Contains("Идёт проверка");i++)System.Threading.Thread.Sleep(250);
        if(Read(GetDlgItem(h,92)).Contains("Идёт проверка"))throw new Exception("Still busy");
    }
    public static void Dashboard(IntPtr h) {
        if (!IsWindowVisible(GetDlgItem(h,94)) || !IsWindowVisible(GetDlgItem(h,95)) || Read(GetDlgItem(h,94)).Length==0)
            throw new Exception("Dashboard");
        Command(h,98);
        if(!IsWindowVisible(GetDlgItem(h,150)) || IsWindowVisible(GetDlgItem(h,98)))throw new Exception("Expand");
        Cards(h);
        Command(h,99);
        if(IsWindowVisible(GetDlgItem(h,150)) || !IsWindowVisible(GetDlgItem(h,98)))throw new Exception("Collapse");
        Command(h,94);
        if(!Read(GetDlgItem(h,91)).StartsWith(Read(GetDlgItem(h,106))) || IsWindowVisible(GetDlgItem(h,95)))
            throw new Exception("Profiles");
        Verify(h,0,4);
    }
    [DllImport("user32.dll", CharSet=CharSet.Unicode, EntryPoint="SendMessageTimeoutW")] static extern IntPtr SetText(IntPtr h, uint msg, IntPtr w, string text, uint flags, uint ms, out IntPtr result);
    [DllImport("user32.dll")] static extern bool IsWindowEnabled(IntPtr h);
    public static void Search(IntPtr h,string filter,int count,string path) {
        IntPtr result;
        if (SetText(GetDlgItem(h,120),12,IntPtr.Zero,filter,2,4000,out result)==IntPtr.Zero)throw new Exception("Search");
        var list=GetDlgItem(h,121);
        if (SendMessageTimeoutW(list,0x018B,IntPtr.Zero,IntPtr.Zero,2,4000,out result)==IntPtr.Zero || result.ToInt32()!=count)
            throw new Exception("Results "+filter+" "+result);
        if (IsWindowVisible(list)!=(count>0) || IsWindowVisible(GetDlgItem(h,122))!=(count==0))
            throw new Exception("Empty state");
        if (IsWindowEnabled(GetDlgItem(h,201))!=(count>0) || IsWindowEnabled(GetDlgItem(h,203))!=(count>0))
            throw new Exception("Profile actions");
        if (count>0 && !Read(GetDlgItem(h,92)).StartsWith(path)) throw new Exception("Wrong profile");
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
        $buttons=@(4,4,5,4,4,6,4,3,3,5)
        $hwnd=$process.MainWindowHandle
        if ($env:RUNNER_ENVIRONMENT -eq 'github-hosted') {
            Add-Type -AssemblyName System.Drawing
            function Save-GameShiftWindow([string]$name,[int]$width,[int]$height) {
                if ($width -gt 1600) {
                    # The hosted desktop is 1024 px. Render a larger client area off screen.
                    if (![GameShiftNavigation]::SetWindowPos($hwnd,[IntPtr]::Zero,0,0,$width,$height,0x404)) {throw 'Ошибка изменения размера окна'}
                } else { [void][GameShiftNavigation]::MoveWindow($hwnd,0,0,$width,$height,$true) }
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
            [GameShiftNavigation]::Lab($hwnd)
            Save-GameShiftWindow 'GameShift-Lab.png' 1120 740
            [GameShiftNavigation]::Verify($hwnd,0,4)
            [GameShiftNavigation]::Dashboard($hwnd)
            [GameShiftNavigation]::Verify($hwnd,6,4)
            [GameShiftNavigation]::Search($hwnd,'',0,'')
            [GameShiftNavigation]::Verify($hwnd,0,4)
            Start-Sleep -Milliseconds 2200
            Save-GameShiftWindow 'GameShift-Dark.png' 1120 740
            [GameShiftNavigation]::ServicePlan($hwnd)
            Save-GameShiftWindow 'GameShift-Services.png' 1120 740
            [GameShiftNavigation]::Command($hwnd,97)
            Save-GameShiftWindow 'GameShift-Services-Light.png' 970 590
            [GameShiftNavigation]::Command($hwnd,203)
            [GameShiftNavigation]::Verify($hwnd,0,4)
            Save-GameShiftWindow 'GameShift-Light.png' 970 590
            [GameShiftNavigation]::Verify($hwnd,8,3)
            [GameShiftNavigation]::Command($hwnd,200)
            [GameShiftNavigation]::Verify($hwnd,0,4)
            [GameShiftNavigation]::BeginDiagnostic($hwnd)
            Save-GameShiftWindow 'GameShift-Scan.png' 1120 740
            [GameShiftNavigation]::WaitDiagnostic($hwnd)
            Save-GameShiftWindow 'GameShift-Diagnostics.png' 1120 740
            [GameShiftNavigation]::Command($hwnd,97)
            Save-GameShiftWindow 'GameShift-Diagnostics-Light.png' 970 590
            [GameShiftNavigation]::Command($hwnd,97)
            [GameShiftNavigation]::TestDiagnostic($hwnd)
            [GameShiftNavigation]::Verify($hwnd,0,4)
            [void][GameShiftNavigation]::MoveWindow($hwnd,0,0,1120,740,$true)
        }
        if ($Mode -eq 'Gallery') {
            if ($env:RUNNER_ENVIRONMENT -ne 'github-hosted') {throw 'Требуется чистая машина GitHub'}
            [GameShiftNavigation]::Command($hwnd,99)
            Save-GameShiftWindow 'GameShift-Details.png' 1120 740
            Save-GameShiftWindow 'GameShift-Wide.png' 1920 1080
            [GameShiftNavigation]::Command($hwnd,97)
            Save-GameShiftWindow 'GameShift-Compact.png' 970 590
            [GameShiftNavigation]::Command($hwnd,97)
            [GameShiftNavigation]::Command($hwnd,99)
            $pages=@('Home','Optimize','Processes','Network','Summary','Performance','Games','History','Settings','About')
            foreach ($page in 1..9) {
                [GameShiftNavigation]::Verify($hwnd,$page,$buttons[$page])
                if ($page -eq 2) {[GameShiftNavigation]::WaitReport($hwnd)}
                if ($page -notin @(4,5)) {[GameShiftNavigation]::Cards($hwnd)}
                Save-GameShiftWindow ("GameShift-"+$pages[$page]+".png") 1120 740
            }
            [GameShiftNavigation]::Verify($hwnd,4,4)
            [GameShiftNavigation]::Command($hwnd,141)
            Save-GameShiftWindow 'GameShift-Findings.png' 1120 740
            [GameShiftNavigation]::Command($hwnd,201)
            [GameShiftNavigation]::WaitReport($hwnd)
            Save-GameShiftWindow 'GameShift-Hardware.png' 1120 740
            [GameShiftNavigation]::Command($hwnd,202)
            [GameShiftNavigation]::WaitReport($hwnd)
            Save-GameShiftWindow 'GameShift-Events.png' 970 590
            [GameShiftNavigation]::Command($hwnd,203)
            [GameShiftNavigation]::WaitReport($hwnd)
            Save-GameShiftWindow 'GameShift-Threads.png' 1120 740
            [GameShiftNavigation]::Verify($hwnd,5,6)
            [GameShiftNavigation]::Command($hwnd,131)
            Save-GameShiftWindow 'GameShift-Samples.png' 1120 740
            [GameShiftNavigation]::Verify($hwnd,2,5)
            foreach ($index in 1..3) {
                [GameShiftNavigation]::Command($hwnd,(200+$index))
                [GameShiftNavigation]::WaitReport($hwnd)
                Save-GameShiftWindow ("GameShift-Process-"+$index+".png") 1120 740
            }
            [GameShiftNavigation]::Verify($hwnd,3,4)
            [GameShiftNavigation]::Command($hwnd,203)
            [GameShiftNavigation]::WaitReport($hwnd)
            [GameShiftNavigation]::CheckConnections($hwnd)
            Save-GameShiftWindow 'GameShift-Connections.png' 1120 740
            [GameShiftNavigation]::Verify($hwnd,8,3)
            [GameShiftNavigation]::Command($hwnd,202)
            [GameShiftNavigation]::WaitReport($hwnd)
            Save-GameShiftWindow 'GameShift-Resources.png' 970 590
            return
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
        [GameShiftNavigation]::Verify($hwnd,0,4)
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
            PageVisits=$pagesChecked;ThemeChanges=$(if ($env:RUNNER_ENVIRONMENT -eq 'github-hosted') {26} else {22});DuplicateRejected=$true
            GdiBefore=$gdi[1];GdiAfter=$gdi[-1];HandlesBefore=$handles[1];HandlesAfter=$handles[-1]
            Hidden=$hidden;Restored=$true;IdleSeconds=$duration;IdleCpuPercent=$cpuIdle
            ServicesChecked=($env:RUNNER_ENVIRONMENT -eq 'github-hosted')
            CardsChecked=($env:RUNNER_ENVIRONMENT -eq 'github-hosted')
            DiagnosticsChecked=($env:RUNNER_ENVIRONMENT -eq 'github-hosted')
            LabChecked=($env:RUNNER_ENVIRONMENT -eq 'github-hosted');ConnectionsChecked=$true;PrivateSamples=$privateSamples.Count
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
    # A fresh hosted runner has no user profiles. Never replace an existing game list.
    if ($env:RUNNER_ENVIRONMENT -eq 'github-hosted' -and $env:GITHUB_ACTIONS -eq 'true') {
        $settings=Join-Path ([Environment]::GetFolderPath('LocalApplicationData')) 'Sasha Studios\GameShift\settings.json'
        $original=[IO.File]::ReadAllText($settings)
        if ($original -cne '{"dark":1,"auto":0,"games":[]}') {throw 'Ожидались чистые настройки стенда'}
        $demo=@('C:\Тестовые игры\Аркада\Orbit.exe','D:\Тестовые игры\Гонки\Sprint.exe','D:\Тестовые игры\Космос\Orbit.exe','C:\Тестовые игры\Стратегии\Citadel.exe')
        $encoded=foreach ($item in $demo) {
            '"'+(($item.ToCharArray() | ForEach-Object { '\u{0:x4}' -f [int]$_ }) -join '')+'"'
        }
        $fixture='{"dark":1,"auto":0,"manual":4,"games":['+($encoded -join ',')+']}'
        $trial=$null
        try {
            [IO.File]::WriteAllText($settings,$fixture)
            $trial=Start-Process -FilePath $path -PassThru
            if (!$trial.WaitForInputIdle(15000)) {throw 'Проверка профилей зависла'}
            $trial.Refresh()
            $hwnd=$trial.MainWindowHandle
            [GameShiftNavigation]::Verify($hwnd,6,4)
            [GameShiftNavigation]::Search($hwnd,'ORBIT',2,$demo[0])
            [GameShiftNavigation]::Search($hwnd,'кОсМос',1,$demo[2])
            [GameShiftNavigation]::Search($hwnd,'nothing',0,'')
            [GameShiftNavigation]::Command($hwnd,124)
            [GameShiftNavigation]::Search($hwnd,'',4,$demo[0])
            Save-GameShiftWindow 'GameShift-Profiles.png' 1120 740
            if (!$trial.CloseMainWindow() -or !$trial.WaitForExit(15000) -or $trial.ExitCode -ne 0) {throw 'Не удалось закрыть окно профилей'}
            if ([IO.File]::ReadAllText($settings) -cne $fixture) {throw 'Поиск изменил настройки'}
            $report.Stress['ProfilesChecked']=$true
        } finally {
            if ($trial -and !$trial.HasExited) {[void]$trial.CloseMainWindow(); [void]$trial.WaitForExit(5000)}
            if ([IO.File]::ReadAllText($settings) -ceq $fixture) {[IO.File]::WriteAllText($settings,$original)}
        }
    }
}
$report | ConvertTo-Json -Depth 4
