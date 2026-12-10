<#
  Тестовый (самоподписанный) сертификат подписи кода — только для лабораторной.
  Windows ему НЕ доверяет, пока он не добавлен в доверенные (шаг 2) — это и есть демонстрация
  того, зачем нужен сертификат от настоящего ЦС (DigiCert, Sectigo и т.п.).

  .\new-test-certificate.ps1 -Password 'пароль'            # создать .pfx
  .\new-test-certificate.ps1 -Password 'пароль' -Trust     # + доверять ему на ЭТОМ компьютере (нужен админ)
#>
param(
    [Parameter(Mandatory)][string]$Password,
    [switch]$Trust
)
$ErrorActionPreference = 'Stop'
$dir = Join-Path $PSScriptRoot 'cert'
New-Item -ItemType Directory -Force $dir | Out-Null

$cert = New-SelfSignedCertificate -Type CodeSigningCert -Subject 'CN=VE Test Code Signing, O=VE' `
        -KeyAlgorithm RSA -KeyLength 3072 -HashAlgorithm SHA256 `
        -CertStoreLocation Cert:\CurrentUser\My -NotAfter (Get-Date).AddYears(2)

$sec = ConvertTo-SecureString $Password -AsPlainText -Force
Export-PfxCertificate -Cert $cert -FilePath "$dir\ve-codesign.pfx" -Password $sec | Out-Null
Export-Certificate    -Cert $cert -FilePath "$dir\ve-codesign.cer" | Out-Null
Write-Host "Создано: $dir\ve-codesign.pfx (закрытый ключ, НЕ коммитить) и ve-codesign.cer (публичный)"

if ($Trust) {
    Import-Certificate -FilePath "$dir\ve-codesign.cer" -CertStoreLocation Cert:\LocalMachine\Root            | Out-Null
    Import-Certificate -FilePath "$dir\ve-codesign.cer" -CertStoreLocation Cert:\LocalMachine\TrustedPublisher | Out-Null
    Write-Host 'Сертификат добавлен в доверенные на этом компьютере.'
}
