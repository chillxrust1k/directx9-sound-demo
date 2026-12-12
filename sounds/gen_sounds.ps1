$soundDir = Join-Path (Get-Location) "sounds"
if (!(Test-Path $soundDir)) { New-Item -ItemType Directory -Path $soundDir }

$effects = @{
    "move_forward.wav"  = 440
    "move_backward.wav" = 330
    "move_left.wav"     = 392
    "move_right.wav"    = 523
    "rot_cw.wav"        = 659
    "rot_ccw.wav"       = 587
    "scale_up.wav"      = 880
    "scale_down.wav"    = 220
}

$sampleRate = 22050
$durationSeconds = 0.15

foreach ($file in $effects.Keys) {
    $frequency = $effects[$file]
    $filePath = Join-Path $soundDir $file
    
    $samplesCount = [int]($sampleRate * $durationSeconds)
    $bytes = New-Object byte[] (44 + $samplesCount * 2)

    [System.Text.Encoding]::ASCII.GetBytes("RIFF").CopyTo($bytes, 0)
    [System.BitConverter]::GetBytes([int32](36 + $samplesCount * 2)).CopyTo($bytes, 4)
    [System.Text.Encoding]::ASCII.GetBytes("WAVEfmt ").CopyTo($bytes, 8)
    [System.BitConverter]::GetBytes([int32]16).CopyTo($bytes, 16)
    [System.BitConverter]::GetBytes([int16]1).CopyTo($bytes, 20)
    [System.BitConverter]::GetBytes([int16]1).CopyTo($bytes, 22)
    [System.BitConverter]::GetBytes([int32]$sampleRate).CopyTo($bytes, 24)
    [System.BitConverter]::GetBytes([int32]($sampleRate * 2)).CopyTo($bytes, 28)
    [System.BitConverter]::GetBytes([int16]2).CopyTo($bytes, 32)
    [System.BitConverter]::GetBytes([int16]16).CopyTo($bytes, 34)
    [System.Text.Encoding]::ASCII.GetBytes("data").CopyTo($bytes, 36)
    [System.BitConverter]::GetBytes([int32]($samplesCount * 2)).CopyTo($bytes, 40)

    for ($i = 0; $i -lt $samplesCount; $i++) {
        $t = $i / $sampleRate
        $sample = [math]::Sin(2 * [math]::PI * $frequency * $t)
        $shortVal = [int16]($sample * 16000)
        [System.BitConverter]::GetBytes($shortVal).CopyTo($bytes, 44 + $i * 2)
    }

    [System.IO.File]::WriteAllBytes($filePath, $bytes)
    Write-Host "Created: sounds/$file" -ForegroundColor Green
}