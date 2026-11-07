$ErrorActionPreference = 'Stop'
$sourceFolder = $PSScriptRoot
[xml]$pcbXml = Get-Content -LiteralPath (Join-Path $sourceFolder 'Adafruit TS3USB30 USB 1 to 2 Switch.brd')
$board = $pcbXml.eagle.drawing.board
$packages = @{}
foreach ($lib in $board.libraries.library) { foreach ($pkg in $lib.packages.package) { $packages[($lib.name + '/' + $pkg.name)] = $pkg } }
function Map-Point($element, $px, $py) {
    $angle = 0.0
    if ($element.rot) { $angle = [double]($element.rot -replace '[^0-9.\-]', '') }
    $theta = $angle * [Math]::PI / 180
    $xx = [double]$px; $yy = [double]$py
    if ([string]$element.rot -match 'M') { $xx = -$xx }
    return @(([double]$element.x + $xx * [Math]::Cos($theta) - $yy * [Math]::Sin($theta)), ([double]$element.y + $xx * [Math]::Sin($theta) + $yy * [Math]::Cos($theta)))
}
$pads = @(); $smds = @(); $components = @(); $slots = @(); $mounts = @()
foreach ($element in $board.elements.element) {
    $pkg = $packages[($element.library + '/' + $element.package)]
    foreach ($pad in $pkg.pad) {
        if (!$pad) { continue }
        $pt = Map-Point $element $pad.x $pad.y
        $item = @{ element=[string]$element.name; name=[string]$pad.name; x=$pt[0]; y=$pt[1]; drill=[double]$pad.drill; diameter=([string]$pad.diameter); shape=([string]$pad.shape) }
        $pads += $item
        if ($element.package -eq 'MOUNTINGHOLE_2.5_PLATED') { $mounts += $item }
    }
    foreach ($pad in $pkg.smd) {
        if (!$pad) { continue }
        $corners = @()
        $padAngle = 0.0
        if ($pad.rot) { $padAngle = [double]($pad.rot -replace '[^0-9.\-]', '') * [Math]::PI / 180 }
        foreach ($delta in @(@(-1,-1),@(1,-1),@(1,1),@(-1,1))) {
            $dx = $delta[0]*[double]$pad.dx/2; $dy = $delta[1]*[double]$pad.dy/2
            $corners += ,(Map-Point $element ([double]$pad.x + $dx*[Math]::Cos($padAngle) - $dy*[Math]::Sin($padAngle)) ([double]$pad.y + $dx*[Math]::Sin($padAngle) + $dy*[Math]::Cos($padAngle)))
        }
        $smds += @{element=[string]$element.name; name=[string]$pad.name; corners=$corners}
    }
    if ($element.name -eq 'X1') {
        foreach ($wire in $pkg.wire | Where-Object { $_.layer -eq '46' }) {
            $slots += @{a=(Map-Point $element $wire.x1 $wire.y1); b=(Map-Point $element $wire.x2 $wire.y2); curve=([string]$wire.curve)}
        }
    }
    if ($element.name -match '^[CR][0-9]+$|^U[12]$|^D1$|^X1$') {
        $components += @{ name=[string]$element.name; value=[string]$element.value; package=[string]$element.package; x=[double]$element.x; y=[double]$element.y; rot=[string]$element.rot }
    }
}
$outline = @($board.plain.wire | Where-Object { $_.layer -eq '20' } | ForEach-Object { @{a=@([double]$_.x1,[double]$_.y1);b=@([double]$_.x2,[double]$_.y2);curve=[string]$_.curve} })
$data = @{source='https://github.com/adafruit/Adafruit-TS3USB30-PCB'; board_outline_mm=@(20.32,22.86); corner_radius_mm=2.54; nominal_board_thickness_mm=1.57; thickness_basis='Eagle two-layer stack: 1.5 mm dielectric + 2 x 0.035 mm copper; physical board thickness unmeasured'; published_total_mm=@(24.0,20.3,4.9); outline=$outline;mounts=$mounts;pads=$pads;smds=$smds;usb_milled_slots=$slots;components=$components}
$data | ConvertTo-Json -Depth 12 | Set-Content -LiteralPath (Join-Path $sourceFolder 'source-geometry.json')
Write-Output ('Extracted: '+$mounts.Count+' mounts, '+$pads.Count+' plated holes, '+$smds.Count+' SMD pads, '+$slots.Count+' USB slot edges.')
