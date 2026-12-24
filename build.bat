@echo off
setlocal

rem Settings: 1 = enabled, 0 = disabled.
rem HOT_RELOAD controls on-save and on-save-shaders, called on Ctrl+S.
rem Ctrl+S requires the VSERunOnSave extension and the root .vserunonsave file.
rem Changing other settings requires a full build and engine restart.
set "HOT_RELOAD=1"
set "ENGINE_INTERNAL=1"
set "ENGINE_SLOW=1"
rem These toggles apply to full builds. Explicit shaders/assets modes always run.
set "BUILD_SHADERS=1"
set "BUILD_ASSETS=1"

rem No argument or "all": full build. "game": DLL only.
rem "shaders" and "assets": just that stage. on-save modes honor HOT_RELOAD.
set "BuildMode=full"
if "%~1"=="" goto :mode_ready
if /i "%~1"=="all" goto :mode_ready
if /i "%~1"=="game" (
    set "BuildMode=game"
    goto :mode_ready
)
if /i "%~1"=="shaders" (
    set "BuildMode=shaders"
    goto :mode_ready
)
if /i "%~1"=="assets" (
    set "BuildMode=assets"
    goto :mode_ready
)
if /i "%~1"=="on-save" (
    if not "%HOT_RELOAD%"=="1" exit /b 0
    set "BuildMode=game"
    goto :mode_ready
)
if /i "%~1"=="on-save-shaders" (
    if not "%HOT_RELOAD%"=="1" exit /b 0
    set "BuildMode=shaders"
    goto :mode_ready
)
echo Usage: build.bat [game ^| shaders ^| assets ^| all ^| on-save ^| on-save-shaders]
exit /b 2

:mode_ready
set "BuildRoot=%~dp0"
powershell.exe -NoLogo -NoProfile -NonInteractive -ExecutionPolicy Bypass -File "%BuildRoot%vs\Sync-Projects.ps1"
if errorlevel 1 exit /b 1
if not exist "%BuildRoot%build\" mkdir "%BuildRoot%build"
if not exist "%BuildRoot%build\" exit /b 1
set "LockAttempts=0"

rem An open file handle serializes all build modes; exit releases it.
rem The guard file stays on disk. Its existence does not mean a build is active.
:acquire_lock
set "BuildEntered="
(
    call :locked_build 9>"%BuildRoot%build\build.guard"
) 2>nul
set "BuildResult=%ERRORLEVEL%"
if defined BuildEntered exit /b %BuildResult%
set /a LockAttempts+=1 >nul
if %LockAttempts% geq 60 (
    echo Another build is still running. Try again when it finishes.
    exit /b 1
)
ping 127.0.0.1 -n 2 >nul
goto :acquire_lock

:locked_build
set "BuildEntered=1"
rem Restore diagnostics while hiding only failed lock-acquisition messages.
call :build 2>&1
exit /b %ERRORLEVEL%

:build
set "VSLANG=1033"
pushd "%BuildRoot%build"
if errorlevel 1 exit /b 1
if /i "%BuildMode%"=="shaders" goto :shaders
call :setup_compiler
if errorlevel 1 goto :failed

set "WindowsSDKVersion="
for /f "tokens=2*" %%A in ('reg query "HKLM\SOFTWARE\Microsoft\Windows Kits\Installed Roots" /v KitsRoot10 2^>nul') do set "WindowsSdkDir=%%B"
if not defined WindowsSdkDir set "WindowsSdkDir=%ProgramFiles(x86)%\Windows Kits\10\"
if not defined WindowsSdkDir set "WindowsSdkDir=%ProgramFiles%\Windows Kits\10\"
if not "%WindowsSdkDir:~-1%"=="\" set "WindowsSdkDir=%WindowsSdkDir%\"
for /f "delims=" %%V in ('dir /b /ad /o-n "%WindowsSdkDir%Include" 2^>nul') do (
    if not defined WindowsSDKVersion set "WindowsSDKVersion=%%V\"
)
if not defined WindowsSDKVersion (
    echo Windows SDK headers not found under "%WindowsSdkDir%Include"
    goto failed
)
set "UniversalCRTSdkDir=%WindowsSdkDir%"
set "INCLUDE=%WindowsSdkDir%Include\%WindowsSDKVersion%ucrt;%WindowsSdkDir%Include\%WindowsSDKVersion%um;%WindowsSdkDir%Include\%WindowsSDKVersion%shared;%WindowsSdkDir%Include\%WindowsSDKVersion%winrt;%WindowsSdkDir%Include\%WindowsSDKVersion%cppwinrt;%INCLUDE%"
set "LIB=%WindowsSdkDir%Lib\%WindowsSDKVersion%ucrt\x64;%WindowsSdkDir%Lib\%WindowsSDKVersion%um\x64;%LIB%"
set "LIBPATH=%WindowsSdkDir%Lib\%WindowsSDKVersion%ucrt\x64;%WindowsSdkDir%Lib\%WindowsSDKVersion%um\x64;%LIBPATH%"

if /i "%BuildMode%"=="game" goto :compiler_flags
if /i "%BuildMode%"=="assets" goto :compiler_flags
if not "%BUILD_SHADERS%"=="1" goto :compiler_flags

:shaders
echo [shaders] Compiling HLSL shaders...
if not exist "%VULKAN_SDK%\Bin\dxc.exe" (
    echo Shader compiler not found: "%VULKAN_SDK%\Bin\dxc.exe"
    goto :failed
)
if not exist CompiledShaders mkdir CompiledShaders
if not exist CompiledShaders goto :failed
if not exist CompiledShaders\pending mkdir CompiledShaders\pending
if not exist CompiledShaders\pending goto :failed
rem Compile the whole set before publishing anything. build.guard protects readers.
set "ShaderRoot=%BuildRoot%engine\source\Graphics\Vulkan\shaders"
for %%f in ("%ShaderRoot%\*.hlsl" "%ShaderRoot%\UI\*.hlsl") do (
    "%VULKAN_SDK%\Bin\dxc.exe" -spirv -fvk-use-dx-layout -fspv-target-env=vulkan1.3 -I "%BuildRoot%engine\source\Graphics\Vulkan\shaders" -T vs_6_0 -E VSMain "%%f" -Fo "CompiledShaders\pending\%%~nf.vert.spv" || goto :failed
    "%VULKAN_SDK%\Bin\dxc.exe" -spirv -fvk-use-dx-layout -fspv-target-env=vulkan1.3 -I "%BuildRoot%engine\source\Graphics\Vulkan\shaders" -T ps_6_0 -E PSMain "%%f" -Fo "CompiledShaders\pending\%%~nf.frag.spv" || goto :failed
)
for %%f in ("%ShaderRoot%\compute\*.hlsl") do (
    "%VULKAN_SDK%\Bin\dxc.exe" -spirv -fvk-use-dx-layout -fspv-target-env=vulkan1.3 -I "%ShaderRoot%" -T cs_6_0 -E CSMain "%%f" -Fo "CompiledShaders\pending\%%~nf.comp.spv" || goto :failed
)
for %%f in ("%ShaderRoot%\*.hlsl" "%ShaderRoot%\UI\*.hlsl") do (
    move /y "CompiledShaders\pending\%%~nf.vert.spv" "CompiledShaders\%%~nf.vert.spv" >nul || goto :failed
    move /y "CompiledShaders\pending\%%~nf.frag.spv" "CompiledShaders\%%~nf.frag.spv" >nul || goto :failed
)
for %%f in ("%ShaderRoot%\compute\*.hlsl") do (
    move /y "CompiledShaders\pending\%%~nf.comp.spv" "CompiledShaders\%%~nf.comp.spv" >nul || goto :failed
)
>CompiledShaders\shaders.ready.tmp echo SHADERS_READY
move /y CompiledShaders\shaders.ready.tmp CompiledShaders\shaders.ready >nul || goto :failed
if /i "%BuildMode%"=="shaders" goto :success

:compiler_flags
set CommonCompilerFlags=-MTd^
 -nologo^
 -Gm-^
 -GR-^
 -EHsc^
 -Od^
 -Oi^
 -WX^
 -W4^
 -wd4201^
 -wd4100^
 -wd4189^
 -wd4505^
 -wd4211^
 -DENGINE_INTERNAL=%ENGINE_INTERNAL%^
 -DENGINE_SLOW=%ENGINE_SLOW%^
 -DENGINE_WIN32=1^
 -DVK_USE_PLATFORM_WIN32_KHR^
 -DUNICODE^
 -D_UNICODE^
 -FC^
 -Z7^
 -I..\engine\source\Core^
 -I..\engine\source\Assets^
 -I..\AssetBuilder^
 -I..\engine\source^
 -I..\engine\source\Game\src\Assets^
 -I..\engine\source\Game\src^
 -I..\engine\source\Game\src\Editor^
 -I..\engine\source\Game\src\UI^
 -I..\engine\source\Game\src\Physics^
 -I..\engine\source\Game\src\Animations^
 -I..\engine\source\Platform\PlatformApi^
 -I..\engine\source\Platform\win32\include^
 -I..\engine\source\Platform\win32\src^
 -I..\engine\source\Graphics\Vulkan^
 -I"%VULKAN_SDK%\Include"

set CommonLinkerFlags=-incremental:no^
 -opt:ref^
 -LIBPATH:"%VULKAN_SDK%\Lib"

if /i "%BuildMode%"=="game" goto :game
if /i "%BuildMode%"=="assets" goto :assets
if not "%BUILD_ASSETS%"=="1" goto :game

:assets
echo [assets] Building AssetBuilder and packing assets...
cl %CommonCompilerFlags%^
 ..\AssetBuilder\Main.cpp^
 -FeAssetBuilder.exe^
 /link %CommonLinkerFlags%
if errorlevel 1 goto :failed
.\AssetBuilder.exe
if errorlevel 1 goto :failed
if /i "%BuildMode%"=="assets" goto :success

:game
echo [game] Building Game.dll...
rem Publish a complete DLL only after a successful compile and link.
echo WAITING_FOR_PDB > lock.tmp
del Game_build.dll >nul 2>nul
cl %CommonCompilerFlags%^
 -LD ..\engine\source\Game\src\Game.cpp^
 -FmGame.map^
 -FeGame_build.dll^
 /link %CommonLinkerFlags%^
 -PDB:game_%random%_%random%.pdb^
 -IMPLIB:Game.lib^
 -EXPORT:GameUpdateAndRender^
 -EXPORT:GameGetSoundSamples
if errorlevel 1 goto :failed
move /y Game_build.dll Game.dll >nul
if errorlevel 1 goto :failed
del lock.tmp >nul 2>nul
if /i "%BuildMode%"=="game" goto :success

echo [platform] Building Engine.exe...
cl %CommonCompilerFlags%^
 ..\engine\source\Platform\win32\Program.cpp^
 -FmEngine.map^
 -FeEngine.exe^
 /link %CommonLinkerFlags%^
 /SUBSYSTEM:CONSOLE^
 /ENTRY:WinMainCRTStartup^
 user32.lib^
 gdi32.lib^
 winmm.lib^
 dsound.lib^
 dxguid.lib^
 Xinput.lib^
 vulkan-1.lib
if errorlevel 1 goto :failed

:success
echo Build complete: %BuildMode%.
popd
exit /b 0

:failed
del lock.tmp Game_build.dll >nul 2>nul
echo.
echo BUILD FAILED
popd
exit /b 1

:setup_compiler
if /i "%VSCMD_ARG_TGT_ARCH%"=="x64" (
    where cl >nul 2>nul
    if not errorlevel 1 exit /b 0
)
set "VSWhere=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%VSWhere%" (
    echo Visual Studio C++ tools not found: missing vswhere.exe.
    exit /b 1
)
set "VSPath="
for /f "usebackq delims=" %%V in (`"%VSWhere%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSPath=%%V"
if not defined VSPath (
    echo Install the Visual Studio Desktop development with C++ workload.
    exit /b 1
)
call "%VSPath%\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 exit /b 1
exit /b 0
