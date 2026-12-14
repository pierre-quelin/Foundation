@ECHO OFF
SETLOCAL enabledelayedexpansion
SET TARGET=Foundation

REM Support Windows 32 bits/64 bits
IF ["%ProgramFiles(x86)%"] == [""] (
set PROG_FILES_X86=%ProgramFiles%
) ELSE (
set "PROG_FILES_X86=%ProgramFiles(x86)%"
)

REM CMake path (ajout de ProgramFiles 64 bits et PATH par défaut)
SET CMAKE="cmake.exe"
IF EXIST "%PROG_FILES_X86%\CMake 2.8" SET CMAKE="%PROG_FILES_X86%\CMake 2.8\bin\cmake"
IF EXIST "%PROG_FILES_X86%\CMake" SET CMAKE="%PROG_FILES_X86%\CMake\bin\cmake"
IF EXIST "%ProgramFiles%\CMake" SET CMAKE="%ProgramFiles%\CMake\bin\cmake"

REM Description.xml check (validate + recurse)
IF EXIST "%~dp0..\Description.xml" (
    CALL "%~dp0ResolveDescription.bat"
    IF ERRORLEVEL 1 EXIT /B 1
    SET "_DEPS_PY="
    WHERE python >NUL 2>&1
    IF NOT ERRORLEVEL 1 (
        SET "_DEPS_PY=python"
    ) ELSE (
        WHERE py >NUL 2>&1
        IF ERRORLEVEL 1 (
            ECHO [ERROR] Python 3 required for Description check
            EXIT /B 1
        )
        SET "_DEPS_PY=py -3"
    )
    %_DEPS_PY% "%~dp0Dependencies.py" -d "%~dp0..\Description.xml" check
    IF ERRORLEVEL 1 EXIT /B 1
)

REM Construction de l'application
IF NOT EXIST "%~dp0..\build" MKDIR "%~dp0..\build"
IF NOT EXIST "%~dp0..\build-check\cppcheck" MKDIR "%~dp0..\build-check\cppcheck"
IF NOT EXIST "%~dp0..\dist" MKDIR "%~dp0..\dist"

IF [%BUILD_CONFIG%] == [] (
ECHO unspecified BUILD_CONFIG using [DEBUG]
SET BUILD_CONFIG=DEBUG
)

REM Construction de l'application pour msvc
IF [%BUILD_TARGET:~0,4%] == [msvc] (
SET GENERATOR_MAP=msvc6:Visual Studio 6;msvc9:Visual Studio 9 2008;msvc12:Visual Studio 12 2013;msvc12-x86_64:Visual Studio 12 2013 Win64;msvc14:Visual Studio 14 2015;msvc15:Visual Studio 15 2017;msvc16-x86_64:Visual Studio 16 2019;msvc-latest-x86_64:Visual Studio 18 2026
FOR /F "delims=;" %%a IN ("!GENERATOR_MAP:*%BUILD_TARGET%:=!") DO SET GENERATOR=%%a
PUSHD "%~dp0..\build"
IF NOT EXIST "CMakeCache.txt" %CMAKE% -G "!GENERATOR!" ..
IF ERRORLEVEL 1 EXIT /B 1
POPD
)

REM Construction de l'application pour mingw64
IF [%BUILD_TARGET%] == [mingw64] (
PUSHD %~dp0..\build
IF NOT EXIST "CMakeCache.txt" %CMAKE% -G "MinGW Makefiles" -DCMAKE_TOOLCHAIN_FILE="%~dp0toolchain-windows-mingw64-gcc.cmake" ..
IF ERRORLEVEL 1 EXIT /B 1
POPD
)

REM Recherche de cppcheck (PATH, 64 bits, 32 bits ou Chocolatey)
SET "CPPCHECK="
WHERE cppcheck >NUL 2>&1
IF NOT ERRORLEVEL 1 SET "CPPCHECK=cppcheck"
IF EXIST "%ProgramFiles%\Cppcheck\cppcheck.exe" SET "CPPCHECK=%ProgramFiles%\Cppcheck\cppcheck.exe"
IF EXIST "%PROG_FILES_X86%\Cppcheck\cppcheck.exe" SET "CPPCHECK=%PROG_FILES_X86%\Cppcheck\cppcheck.exe"
IF EXIST "%ProgramData%\chocolatey\bin\cppcheck.exe" SET "CPPCHECK=%ProgramData%\chocolatey\bin\cppcheck.exe"

IF ["%CPPCHECK%"] == [""] (
    ECHO [ERROR] cppcheck.exe introuvable dans le PATH, Program Files ou Chocolatey.
    EXIT /B 1
)

REM Détermination des librairies Cppcheck (MSYS2 ou standard)
SET "CPPCHECK_LIBS=--library=boost"
IF [%BUILD_TARGET:~0,4%] == [msvc] (
    SET "CPPCHECK_LIBS=--library=windows --library=boost"
) ELSE IF NOT ["%MSYS2_ROOT%"] == [""] (
    IF EXIST "%MSYS2_ROOT%\ucrt64\share\Cppcheck\cfg\std.cfg" (
        SET "CPPCHECK_LIBS=--library="%MSYS2_ROOT%\ucrt64\share\Cppcheck\cfg\std.cfg" --library="%MSYS2_ROOT%\ucrt64\share\Cppcheck\cfg\boost.cfg""
    )
) ELSE IF EXIST "C:\msys64\ucrt64\share\Cppcheck\cfg\std.cfg" (
    SET "CPPCHECK_LIBS=--library="C:\msys64\ucrt64\share\Cppcheck\cfg\std.cfg" --library="C:\msys64\ucrt64\share\Cppcheck\cfg\boost.cfg""
)

IF [%BUILD_TARGET%] == [mingw64] (
    IF NOT EXIST "%~dp0..\build\compile_commands.json" (
        ECHO ERROR: build\compile_commands.json not found. Reconfigure the MinGW build first.
        EXIT /B 1
    )
    SET CPPCHECK_INPUT=--project="%~dp0..\build\compile_commands.json"
) ELSE (
    REM Sous MSVC, pointer directement vers le .vcxproj (compatible VS 2019, 2022 et 2026/.slnx)
    SET CPPCHECK_INPUT=--project="%~dp0..\build\foundation.vcxproj" --project-configuration="%BUILD_CONFIG%|x64"
)

REM Deferred suppressions for the generated MyDevice callbacks; leave the findings visible for now.
REM --suppress=functionStatic:*generated*statemachine*MyDevice_sm_decl.h:41
REM --suppress=functionStatic:*generated*statemachine*MyDevice_sm_decl.h:42
REM --suppress=functionStatic:*generated*statemachine*MyDevice_sm_decl.h:50
REM --suppress=functionStatic:*generated*statemachine*MyDevice_sm_decl.h:51
REM --suppress=functionStatic:*generated*statemachine*MyDevice_sm_decl.h:52
"%CPPCHECK%" -j%NUMBER_OF_PROCESSORS% --cppcheck-build-dir="%~dp0..\build-check\cppcheck" ^
   !CPPCHECK_INPUT! ^
   !CPPCHECK_LIBS! --library="%~dp0cppcheck-thirdparty.cfg" ^
   -i"%~dp0..\lib" --suppress=*:*lib/* ^
   -i"*_linux*" --suppress=*:*_linux*/* ^
   --enable=all --suppress=missingIncludeSystem --inconclusive --inline-suppr ^
   --xml --xml-version=2 2> "%~dp0..\dist\cppcheck-result.xml"
IF ERRORLEVEL 1 EXIT /B 1
python.exe "%~dp0CppcheckSummary.py" --xml "%~dp0..\dist\cppcheck-result.xml" --root "%~dp0.." --artifact-name "foundation-%BUILD_TARGET%-cppcheck"
IF ERRORLEVEL 1 EXIT /B 1
EXIT /B 0
