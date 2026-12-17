@echo off

setlocal

set "SYS=%~1"
if "%SYS%"=="" set "SYS=%~dp0..\out\build\windows-driver\driver\VncDrv.sys"
set "CER=%~dp0vncdev.cer"
set "SUBJECT=CN=VncDev"
set "SERVICE=VncDrv"

if not exist "%SYS%" (
    echo [x] No existe el driver: "%SYS%"
    echo     Compila antes: cmake --build --preset windows-driver
    exit /b 1
)

where signtool >nul 2>nul
if errorlevel 1 (
    echo [x] signtool no esta en PATH. Abre el Developer Command Prompt de Visual Studio.
    exit /b 1
)

echo [*] Habilitando testsigning (puede requerir reinicio)...
bcdedit /set testsigning on || exit /b 1

echo [*] Creando/recuperando certificado de desarrollo...
powershell -NoProfile -ExecutionPolicy Bypass -Command ^
  "$c = Get-ChildItem Cert:\CurrentUser\My | Where-Object { $_.Subject -eq '%SUBJECT%' } | Select-Object -First 1; " ^
  "if (-not $c) { $c = New-SelfSignedCertificate -Type Custom -Subject '%SUBJECT%' -KeyUsage DigitalSignature " ^
  "-CertStoreLocation Cert:\CurrentUser\My -TextExtension @('2.5.29.37={text}1.3.6.1.5.5.7.3.3') }; " ^
  "Export-Certificate -Cert $c -FilePath '%CER%' -Force | Out-Null" || exit /b 1

echo [*] Firmando %SYS% ...
signtool sign /fd sha256 /a /s My /n "VncDev" "%SYS%" || exit /b 1

echo [*] Confiando el certificado (Root + TrustedPublisher)...
certutil -addstore Root "%CER%" || exit /b 1
certutil -addstore TrustedPublisher "%CER%" || exit /b 1

echo [*] Registrando y arrancando el servicio...
sc query "%SERVICE%" >nul 2>nul
if errorlevel 1 (
    sc create "%SERVICE%" type= kernel binPath= "%SYS%"
) else (
    sc stop "%SERVICE%" >nul 2>nul
    sc config "%SERVICE%" binPath= "%SYS%"
)
sc start "%SERVICE%" || exit /b 1

echo [ok] VncDrv cargado. Comprueba con: sc query %SERVICE%
endlocal
