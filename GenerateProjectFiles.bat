@echo off
rem Generate Visual Studio project files with Unreal Engine 4.27's own UnrealBuildTool
rem (the Explorer right-click menu may use another engine version's tool and fail).
rem   GenerateProjectFiles.bat                  Epic Games Launcher UE 4.27
rem   GenerateProjectFiles.bat "D:\UE_4.27"     another 4.27 engine (the folder that contains Engine\)
setlocal
set "PROJECT=%~dp0SurvivorArena.uproject"
set "ENGINE=%~1"
if "%ENGINE%"=="" for /f "tokens=2,*" %%A in ('reg query "HKLM\SOFTWARE\EpicGames\Unreal Engine\4.27" /v InstalledDirectory 2^>nul ^| find "InstalledDirectory"') do set "ENGINE=%%B"
if "%ENGINE%"=="" if exist "%ProgramFiles%\Epic Games\UE_4.27\Engine" set "ENGINE=%ProgramFiles%\Epic Games\UE_4.27"
if "%ENGINE%"=="" (
    echo Unreal Engine 4.27 not found. Install it from the Epic Games Launcher,
    echo or give the engine folder: GenerateProjectFiles.bat "D:\UE_4.27"
    goto done
)
echo Engine: %ENGINE%
if exist "%ENGINE%\Engine\Build\InstalledBuild.txt" goto installed
if exist "%ENGINE%\Engine\Build\BatchFiles\GenerateProjectFiles.bat" goto source
:installed
set "UBT=%ENGINE%\Engine\Binaries\DotNET\UnrealBuildTool.exe"
if not exist "%UBT%" (
    echo UnrealBuildTool not found: "%UBT%"
    goto done
)
"%UBT%" -projectfiles -project="%PROJECT%" -game -rocket -progress
goto done
:source
call "%ENGINE%\Engine\Build\BatchFiles\GenerateProjectFiles.bat" -project="%PROJECT%" -game -engine -progress
:done
pause
