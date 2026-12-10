<#
  Сборка установщика 3D Constructor (Windows).
  Visual Studio (IDE) НЕ нужна. Нужны: компилятор (MinGW из Qt или MSVC Build Tools), CMake, Ninja
  (CMake и Ninja можно поставить прямо в установщике Qt: Tools -> CMake, Ninja).
  MinGW: запускайте из PowerShell, где в PATH есть <Qt>\Tools\mingw...\bin, <Qt>\Tools\CMake_64\bin, <Qt>\Tools\Ninja.
  MSVC Build Tools: запускайте из "x64 Native Tools Command Prompt" (-> powershell).

  Примеры:
    .\build-installer.ps1 -QtDir C:\Qt\6.7.2\msvc2019_64
    .\build-installer.ps1 -QtDir C:\Qt\6.7.2\msvc2019_64 -Sign -PfxPassword 'пароль'
#>
param(
    [Parameter(Mandatory)][string]$QtDir,                   # каталог Qt под ваш компилятор (там bin\windeployqt.exe)
    [string]$Generator   = 'Ninja',                          # 'Ninja' — без Visual Studio; можно 'Visual Studio 17 2022'
    [string]$InnoDir     = "${env:ProgramFiles(x86)}\Inno Setup 6",
    [switch]$Sign,                                           # подписать exe и установщик
    [string]$PfxPath     = "$PSScriptRoot\cert\ve-codesign.pfx",
    [string]$PfxPassword = $env:VE_PFX_PASSWORD,
    [string]$TimestampUrl = "http://timestamp.digicert.com",
    [switch]$RequirePortable
)
$ErrorActionPreference = 'Stop'

$root  = Resolve-Path "$PSScriptRoot\..\.."
$build = Join-Path $root 'build-release'
$dist  = Join-Path $root 'dist\ve_course'

# версия берётся из CMakeLists.txt — единственное место, где её нужно менять
$cml = Get-Content (Join-Path $root 'CMakeLists.txt') -Raw
if ($cml -notmatch 'project\(ve_course_qt VERSION (\d+\.\d+\.\d+)') { throw 'Не найдена VERSION в CMakeLists.txt' }
$version = $Matches[1]
Write-Host "== Версия: $version"

function Invoke-Step([string]$title, [scriptblock]$body) {
    Write-Host "== $title"
    & $body
    if ($LASTEXITCODE -ne 0) { throw "Шаг не удался: $title (код $LASTEXITCODE)" }
}

function Sign-File([string]$file) {
    if (-not (Test-Path $PfxPath)) { throw "Нет сертификата: $PfxPath (см. new-test-certificate.ps1)" }
    $signtool = Get-ChildItem "${env:ProgramFiles(x86)}\Windows Kits\10\bin\*\x64\signtool.exe" -ErrorAction SilentlyContinue |
                Sort-Object FullName | Select-Object -Last 1
    if ($signtool) {
        & $signtool.FullName sign /f $PfxPath /p $PfxPassword /fd SHA256 /tr $TimestampUrl /td SHA256 /d '3D Constructor' $file
        if ($LASTEXITCODE -ne 0) { throw "Не удалось подписать $file" }
    } else {
        # без Windows SDK: встроенный в PowerShell способ
        $pwd  = ConvertTo-SecureString $PfxPassword -AsPlainText -Force
        $cert = Get-PfxData -FilePath $PfxPath -Password $pwd | ForEach-Object { $_.EndEntityCertificates[0] }
        $r = Set-AuthenticodeSignature -FilePath $file -Certificate $cert -HashAlgorithm SHA256 -TimestampServer $TimestampUrl
        if ($r.Status -notin 'Valid','UnknownError') { throw "Не удалось подписать ${file}: $($r.StatusMessage)" }
    }
}

$thumbprint = ''
if ($Sign) {
    if (-not (Test-Path $PfxPath)) { throw "Нет сертификата: $PfxPath (см. new-test-certificate.ps1)" }
    $thumbprint = (New-Object Security.Cryptography.X509Certificates.X509Certificate2($PfxPath, $PfxPassword)).Thumbprint
    Write-Host "== Отпечаток сертификата: $thumbprint"
}

# 1. Release-сборка
if (Test-Path $build) { Remove-Item $build -Recurse -Force }   # чтобы не тащить кэш другого генератора
Invoke-Step 'Конфигурация CMake' {
    cmake -S $root -B $build -G $Generator -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH="$QtDir" -DVE_BUILD_TESTS=OFF "-DVE_UPDATE_SIGNER_THUMBPRINT=$thumbprint"
}
Invoke-Step 'Сборка (Release)'   { cmake --build $build --config Release }

# 2. Чистая папка дистрибутива: exe + config\
if (Test-Path $dist) { Remove-Item $dist -Recurse -Force }
Invoke-Step 'cmake --install'    { cmake --install $build --config Release --prefix $dist }

# 3. Зависимости: Qt DLL, плагины платформы/изображений, QML-модули, runtime VC++
#    --qmldir — чтобы windeployqt просканировал import'ы в qml/*.qml (Controls, Layouts, Dialogs)
Invoke-Step 'windeployqt' {
    & "$QtDir\bin\windeployqt.exe" --release --qmldir "$root\qml" --compiler-runtime "$dist\ve_course.exe"
}

Get-ChildItem $dist -Filter 'vc_redist*.exe' -ErrorAction SilentlyContinue | Remove-Item -Force
if ($QtDir -match 'msvc' -and -not (Test-Path "$dist\vcruntime140.dll")) {
    throw 'В дистрибутиве нет vcruntime140.dll: установите компонент C++ (MSVC) из Build Tools'
}

# 4. Подпись приложения (до упаковки, чтобы подписанный exe попал в установщик)
if ($Sign) {
    Write-Host '== Подпись ve_course.exe'
    Sign-File "$dist\ve_course.exe"
}

# 5. Установщик
$iscc = Join-Path $InnoDir 'ISCC.exe'
if (-not (Test-Path $iscc)) { throw "Не найден $iscc — установите Inno Setup 6" }
Invoke-Step 'Inno Setup' { & $iscc "/DAppVersion=$version" "$PSScriptRoot\ve_course.iss" }

$setup = Join-Path $root "dist\installer\3DConstructor-Setup-$version.exe"
if ($Sign) {
    Write-Host '== Подпись установщика'
    Sign-File $setup
}

$portable = Join-Path $root "dist\installer\3DConstructor-Portable-$version.exe"
$sevenZip = @((Get-Command 7z -ErrorAction SilentlyContinue).Source, "$env:ProgramFiles\7-Zip\7z.exe") |
            Where-Object { $_ -and (Test-Path $_) } | Select-Object -First 1
if ($sevenZip) {
    if (Test-Path $portable) { Remove-Item $portable -Force }
    Invoke-Step 'Самораспаковывающийся архив' { & $sevenZip a -mx=9 -sfx7z.sfx $portable "$dist\*" | Out-Null }
    if ($Sign) { Sign-File $portable }
} elseif ($RequirePortable) {
    throw 'Не найден 7-Zip'
} else {
    Write-Warning '7-Zip не найден, самораспаковывающийся архив пропущен'
}

$sums = Get-ChildItem (Join-Path $root 'dist\installer') -Filter *.exe | ForEach-Object {
    '{0}  {1}' -f (Get-FileHash $_.FullName -Algorithm SHA256).Hash.ToLower(), $_.Name
}
[IO.File]::WriteAllText((Join-Path $root 'dist\installer\SHA256SUMS.txt'), (($sums -join "`n") + "`n"), (New-Object Text.UTF8Encoding($false)))

Write-Host "`nГотово: $setup"
Get-Content (Join-Path $root 'dist\installer\SHA256SUMS.txt')
