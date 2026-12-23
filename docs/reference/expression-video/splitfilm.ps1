param([int]$i)
Set-Location $PSScriptRoot
$b=[IO.File]::ReadAllBytes("$PSScriptRoot\clip$i.mp4")
for($j=0;$j -lt $b.Length;$j+=200000){
 $size=[math]::Min(200000,$b.Length-$j)
 $buf=New-Object byte[] $size
 [Array]::Copy($b,$j,$buf,0,$size)
 [IO.File]::WriteAllBytes("$PSScriptRoot\chunk$i-$($j/200000)",$buf)
}
$b.Length
