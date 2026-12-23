param([switch]$Desktop)
$ErrorActionPreference='Stop'
Set-Location $PSScriptRoot
if(!$Desktop){
 $task="hywMovie-$PID"
 $a=New-ScheduledTaskAction -Execute 'powershell.exe' -Argument "-NoProfile -WindowStyle Hidden -ExecutionPolicy Bypass -File $PSCommandPath -Desktop"
 $p=New-ScheduledTaskPrincipal -UserId (whoami) -LogonType Interactive
 Register-ScheduledTask -TaskName $task -Action $a -Principal $p | Out-Null
 try {
   Start-ScheduledTask $task
   Start-Sleep 2
   while ((Get-ScheduledTask $task).State -eq 'Running') { Start-Sleep 1 }
   Get-Content log.txt
   if ((Get-ScheduledTaskInfo $task).LastTaskResult -ne 0) { throw 'Capture failed' }
 } finally { Unregister-ScheduledTask $task -Confirm:$false }
 exit
}
try{
Add-Type -AssemblyName System.Drawing
Add-Type -AssemblyName System.Windows.Forms
Add-Type @'
using System;
using System.Runtime.InteropServices;
public class Win {
 public delegate bool EnumProc(IntPtr h,IntPtr l); [DllImport("user32.dll")] public static extern bool EnumWindows(EnumProc f, IntPtr l); [DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr h,out int pid); public static IntPtr[] List(int id){var a=new System.Collections.Generic.List<IntPtr>(); EnumWindows(delegate(IntPtr h,IntPtr l){int p;GetWindowThreadProcessId(h,out p);if(p==id)a.Add(h);return true;},IntPtr.Zero);return a.ToArray();}
 [DllImport("user32.dll")] public static extern bool SetProcessDPIAware();
 [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h,out RECT r);
 [DllImport("user32.dll")] public static extern bool IsWindowVisible(IntPtr h);
 [DllImport("user32.dll")] public static extern bool SetCursorPos(int x,int y);
 public struct RECT {public int L,T,R,B;}
}
'@
[Win]::SetProcessDPIAware() | Out-Null
$screen=[Windows.Forms.Screen]::PrimaryScreen.Bounds
"$screen" | Set-Content log.txt
if($screen.Width -ne 2780 -or $screen.Height -ne 1518){throw 'Update capture and render geometry for this desktop first'}
if(Test-Path take){throw 'Use a fresh working directory for each take'}
$src="$env:APPDATA\BongoCat\BongoCat"
$root="$PSScriptRoot\take"
$env:BONGO_CAT_DISABLE_NEARBY_MODEL_SCAN='1'
$env:BONGO_CAT_ALLOW_TEST_INSTANCES='1'
New-Item -ItemType Directory -Force "$root\custom-models" | Out-Null
if(!(Test-Path "$root\custom-models\hyw-2.1.0")){Copy-Item "$src\custom-models\hyw-2.1.0" "$root\custom-models" -Recurse}
$cfg=Get-Content "$src\session.json" -Raw | ConvertFrom-Json
$cfg.window.x=950
$cfg.window.y=240
$cfg.window.visible=$true
$cfg.currentModel='hyw-2.1.0'
$names=@((Get-Content .\expressions.json -Raw -Encoding UTF8 | ConvertFrom-Json).PSObject.Properties.Name)
$refs=(Get-Content "$root\custom-models\hyw-2.1.0\hyw.model3.json" -Raw -Encoding UTF8 | ConvertFrom-Json).FileReferences.Expressions
$actual=@($refs | Where-Object {$_.Name -notlike 'Input*'} | ForEach-Object {$_.Name})
if(($names[1..($names.Count-1)] -join '|') -cne ($actual -join '|')){throw 'Expression order changed'}
$panel=New-Object Windows.Forms.Form
$panel.FormBorderStyle='None'
$panel.StartPosition='Manual'
$panel.Bounds=$screen
$panel.BackColor=[Drawing.Color]::FromArgb(248,247,251)
$panel.TopMost=$true
$panel.ShowInTaskbar=$false
$panel.Show()
$old=[Windows.Forms.Cursor]::Position
$target=@(@(.5,.5),@(.06,.5),@(.94,.5),@(.5,.06),@(.5,.94),@(.06,.06),@(.94,.94),@(.94,.06),@(.06,.94),@(.5,.5))
try{
foreach($chapter in 0..($names.Count-1)){
 $i=if($chapter -eq 0){-1}else{[array]::IndexOf([array]$refs.Name,$names[$chapter])}
 if($chapter -gt 0 -and $i -lt 0){throw 'Missing expression'}
 [IO.File]::WriteAllText("$root\session.json",($cfg|ConvertTo-Json -Depth 12))
 $scenario=if($i -lt 0){'idle'}else{"expression-$i"}
 [Win]::SetCursorPos(1390,759)|Out-Null
 $p=Start-Process "$env:LOCALAPPDATA\Programs\BongoCat\BongoCat.exe" -ArgumentList "--ci-smoke --ci-frame-series --ci-pass-through --ci-exit-ms=10600 --ci-model=hyw-2.1.0 --data-root=$root --ci-live2d-scenario=$scenario" -PassThru
 $hw=$null
 for($k=0;$k -lt 160 -and !$hw;$k++){
  [Windows.Forms.Application]::DoEvents()
  Start-Sleep -Milliseconds 50
  foreach($h in [Win]::List($p.Id)){
   $r=New-Object Win+RECT
   [Win]::GetWindowRect($h,[ref]$r)|Out-Null
   if(($r.R-$r.L) -gt 300 -and [Win]::IsWindowVisible($h)){$hw=$h; break}
  }
 }
 if(!$hw){throw 'window missing'}
 Start-Sleep -Milliseconds 750
 [Windows.Forms.Application]::DoEvents()
 [Win]::GetWindowRect($hw,[ref]$r)|Out-Null
 $x0=[int](($r.L+$r.R)/2)-480
 $y0=[int](($r.T+$r.B)/2)-500
 "$scenario $x0 $y0 $($r.R-$r.L) $($r.B-$r.T)" | Add-Content log.txt
 $file="clip$chapter.mp4"
 $enc=Start-Process "$PSScriptRoot\ffmpeg.exe" -ArgumentList "-nostdin -loglevel error -f gdigrab -offset_x $x0 -offset_y $y0 -video_size 960x1000 -framerate 30 -draw_mouse 0 -i desktop -t 8.6 -an -c:v libx264 -crf 15 -preset ultrafast -pix_fmt yuv420p -y $PSScriptRoot\$file" -RedirectStandardError "$PSScriptRoot\ff$i.log" -WindowStyle Hidden -PassThru
 $sw=[Diagnostics.Stopwatch]::StartNew()
 $pts=@()
 while($sw.ElapsedMilliseconds -lt 8600){
  $ms=$sw.ElapsedMilliseconds
  $q=[math]::Max(0,($ms-300)/800)
  $j=[math]::Min(9,[int][math]::Floor($q))
  $f=[math]::Min(1,($q-$j)/.56)
  $f=$f*$f*(3-2*$f)
  $prev=[math]::Max(0,$j-1)
  $x=$target[$prev][0]*(1-$f)+$target[$j][0]*$f
  $y=$target[$prev][1]*(1-$f)+$target[$j][1]*$f
  [Win]::SetCursorPos([int]($x*$screen.Width),[int]($y*$screen.Height))|Out-Null
  $pt=[Windows.Forms.Cursor]::Position
  $pts+="$ms,$($pt.X),$($pt.Y)"
  [Windows.Forms.Application]::DoEvents()
  Start-Sleep -Milliseconds 9
 }
 $pts|Set-Content "pts$chapter.csv" -Encoding ASCII
 if(!$enc.WaitForExit(12000)){throw 'ffmpeg timeout'}
 if(!$p.WaitForExit(8000)){throw 'model timeout'}
 if((Get-Item $file).Length -lt 1024 -or !(Test-Path $file) -or !(Select-String -Quiet 'assertions=passed' "$root\live2d-audit.txt")){throw 'capture failed'}
 "$scenario OK $((Get-Item $file).Length)"|Add-Content log.txt
}
}finally{$panel.Close();[Win]::SetCursorPos($old.X,$old.Y)|Out-Null}
}catch{"$_ $($_.ScriptStackTrace)"|Add-Content log.txt; exit 1}
