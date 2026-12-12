param(
    [Parameter(Mandatory)][ValidateSet('Stock','Shared')][string]$Variant,
    [string]$GameDir = (Join-Path ${env:ProgramFiles(x86)} 'Steam/steamapps/common/swkotor'),
    [switch]$Probe
)

$ErrorActionPreference = 'Stop'
$repo = (Resolve-Path (Join-Path $PSScriptRoot '../..')).Path
$out = Join-Path $repo 'platforms/out'
$compact = Join-Path $out 'lazy-models/candidate'
$source = Join-Path $compact 'user-data'
$testRoot = Join-Path $out ('shared-animation-playtest-' + $Variant.ToLowerInvariant())
$profile = Join-Path $testRoot 'user-data'
$saves = Join-Path $profile 'saves'
$override = Join-Path $profile 'override'
$store = Join-Path $override '.k1models'
$data = Join-Path $testRoot 'data'
$sourceOverride = Join-Path $source 'override'
$exe = Join-Path $out 'k1-private-pc/windows/k1.exe'
if (!(Test-Path -LiteralPath $exe -PathType Leaf)) { throw 'The playtest engine is missing. Build it with platforms\tools\build-portable.cmd.' }
$game = (Resolve-Path -LiteralPath $GameDir).Path
if (!(Test-Path -LiteralPath (Join-Path $game 'chitin.key'))) { throw 'Expected an owned KotOR 1 game data folder.' }

if (!(Test-Path -LiteralPath (Join-Path $testRoot 'fixture-ready'))) {
    if (Test-Path -LiteralPath $testRoot) { throw 'An incomplete animation test profile already exists.' }
    git -C $repo check-ignore --quiet $testRoot
    if ($LASTEXITCODE) { throw 'Animation test destination must be ignored by Git.' }
    $modules = Join-Path $profile 'modules'
    New-Item -ItemType Directory -Path $override,$store,$data,$modules,$saves | Out-Null
    $rigs = @('k1a3c72de2670c5','k1a74d055205e5d','k1afab7720fbe9f','k1a397cdcd86546',
              'k1a54e8596bac01','k1a02c9ce0bbfb8')
    foreach ($file in Get-ChildItem -LiteralPath $sourceOverride -File) {
        if ($file.Extension -notin '.mdl','.mdx' -or $file.BaseName -match '^k1ja' -or $file.BaseName -in $rigs) {
            if ($Variant -eq 'Shared' -and $file.Name -eq 'k1a02c9ce0bbfb8.mdl') {
                Copy-Item -LiteralPath (Join-Path $out 'shared-animation-prototype/k1a02c9ce0bbfb8.mdl') -Destination $override
                continue
            }
            Copy-Item -LiteralPath $file.FullName -Destination $override
            if ($file.Extension -notin '.mdl','.mdx' -or $file.Length -gt 512) { continue }
            $descriptor = Get-Content -LiteralPath $file.FullName
            if ($descriptor[0] -ne 'KLM2' -or $descriptor[1] -notmatch '^[0-9a-f]{64}$' -or
                $descriptor[4] -notmatch '^[A-Za-z0-9._-]+\.delta$') { throw 'Unexpected compact model descriptor.' }
            $baseName = $descriptor[1] + '.base'
            if (!(Test-Path -LiteralPath (Join-Path $store $baseName))) {
                Copy-Item -LiteralPath (Join-Path $sourceOverride ".k1models/$baseName") -Destination $store
            }
            if (!(Test-Path -LiteralPath (Join-Path $data $descriptor[4]))) {
                Copy-Item -LiteralPath (Join-Path $compact ('data/' + $descriptor[4])) -Destination $data
            }
        }
    }
    Copy-Item -LiteralPath (Join-Path $source 'modules/k1sbdune.mod') -Destination $modules
    $dune = @(Get-Content -LiteralPath (Join-Path $source 'modules/sandbox.txt') | Where-Object {$_ -match '\|k1sbdune\|'})
    if ($dune.Count -ne 1) { throw 'Expected a single Dune Sea module entry.' }
    Set-Content -LiteralPath (Join-Path $modules 'sandbox.txt') -Value $dune -Encoding ascii
    $options = Get-Content -LiteralPath (Join-Path $source 'swkotor.ini')
    if (@($options -match '^SAVES=').Count -ne 1) { throw 'Expected a single save alias.' }
    $options -replace '^SAVES=.*$', "SAVES=$saves" | Set-Content -LiteralPath (Join-Path $profile 'swkotor.ini') -Encoding ascii
    Set-Content -LiteralPath (Join-Path $testRoot 'fixture-ready') -Value $Variant
}

$alias = @(Select-String -LiteralPath (Join-Path $profile 'swkotor.ini') -Pattern '^SAVES=')
if ($alias.Count -ne 1 -or $alias[0].Line -ne "SAVES=$saves" -or
    (Resolve-Path -LiteralPath $saves).Path -ne $saves) { throw 'Unexpected test saves alias.' }
$rigMarker = Join-Path $testRoot 'combat-rigs-ready'
if (!(Test-Path -LiteralPath $rigMarker)) {
    # Profiles have independent descriptors. Share only the runtime's read-only
    # content-addressed inputs so the test does not duplicate the game package.
    foreach ($file in Get-ChildItem -LiteralPath $sourceOverride -File) {
        if ($file.Extension -notin '.mdl','.mdx') { continue }
        $destination = Join-Path $override $file.Name
        if (Test-Path -LiteralPath $destination) { continue }
        if ($file.Length -le 512) {
            $descriptor = Get-Content -LiteralPath $file.FullName
            if ($descriptor[0] -eq 'KLM2') {
                if ($descriptor[1] -notmatch '^[0-9a-f]{64}$' -or $descriptor[4] -notmatch '^[A-Za-z0-9._-]+\.delta$') {
                    throw 'Unexpected compact model descriptor.'
                }
                $baseName = $descriptor[1] + '.base'
                foreach ($dependency in @(
                    @{Target=(Join-Path $sourceOverride ".k1models/$baseName"); Link=(Join-Path $store $baseName)},
                    @{Target=(Join-Path $compact ('data/' + $descriptor[4])); Link=(Join-Path $data $descriptor[4])}
                )) {
                    if (!(Test-Path -LiteralPath $dependency.Link)) {
                        New-Item -ItemType HardLink -Path $dependency.Link -Target $dependency.Target | Out-Null
                    }
                }
            }
        }
        Copy-Item -LiteralPath $file.FullName -Destination $destination
    }
    Set-Content -LiteralPath $rigMarker -Value '1' -Encoding ascii
}
if (!$Probe) {
    # Purple is disabled in normal stance selection. Route only this body/stance
    # in these isolated profiles so manual tests can select the same model on Red.
    $table = Get-Content -LiteralPath (Join-Path $source 'override/k1armorrigs.2da')
    if (@($table -match '^\s*\d+\s+pfbcl\s+').Count -ne 1) { throw 'Expected one pfbcl rig mapping.' }
    $table | ForEach-Object {
        if ($_ -match '^\s*\d+\s+pfbcl\s+') { $_ -replace '\bk1a397cdcd86546\b','k1a02c9ce0bbfb8' }
        else { $_ }
    } | Set-Content -LiteralPath (Join-Path $profile 'override/k1armorrigs.2da') -Encoding ascii
}
$env:K2_ASSET_DIR = $game
$env:K2_USER_DIR = $profile
$env:K2_CLOUDSAVES = '0'; $env:K2_WORKSHOP = '0'; $env:K2_LOGFILE = '0'; $env:K2_SKIP_MOVIES = '1'
$env:K1_ENGAGE_PROTOTYPE = '1'; $env:K1_ENGAGE_SANDBOX = '1'; $env:K1_SANDBOX_DEVELOPER = '1'
$env:K1_ENGAGE_ANATOMICAL_RIG = '1'; $env:K1_ENGAGE_RED = '1'; $env:K1_ENGAGE_PURPLE = '1'; $env:K1_ENGAGE_ENEMY_AI = '1'
$env:K1_ENGAGE_ARENA = $null; $env:K1_ENGAGE_ARMOR_TEST = $null; $env:K2_CTL = $null; $env:K2_INPUT = $null
$env:K1_SANDBOX_DUNE_PROBE = $null; $env:K2_HIDDEN = $null; $env:K1_SHARED_ARMOR_TEST = $null
if ($Probe) {
    $env:K2_HIDDEN = '1'; $env:K1_SHARED_ARMOR_TEST = '1'; $env:K1_SANDBOX_MENU_TEST = '1'; $env:K1_WINDOW = '1280x720'
    $env:K2_INPUT = '100:key:81;115:key:81;130:key:40;150:key:40;170:key:81;185:key:40;205:key:81;220:key:40;240:key:40;350:key:40;430:key:40;510:key:40;590:key:40;670:key:40;710:text:Sandbox;750:key:40;830:key:40;1050:quit:0'
}
$log = Join-Path $testRoot 'game-stderr.log'
$process = Start-Process -FilePath $exe -WorkingDirectory $profile -PassThru -RedirectStandardError $log `
    -RedirectStandardOutput (Join-Path $testRoot 'game-stdout.log') -WindowStyle $(if ($Probe) {'Hidden'} else {'Normal'})
if (!$Probe) { return }
if (!$process.WaitForExit(60000)) { $process.Kill(); $process.WaitForExit(); throw 'Animation probe timed out.' }
Select-String -LiteralPath $log -Pattern 'K1_SHARED_ARMOR_|quit requested' | ForEach-Object Line
if ($process.ExitCode -ne 0 -or !(Select-String -LiteralPath $log -Pattern 'K1_SHARED_ARMOR_PASS ' -Quiet)) {
    throw "The $Variant armor probe did not pass. See $log."
}
