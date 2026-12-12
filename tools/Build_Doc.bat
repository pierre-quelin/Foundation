@ECHO OFF
SETLOCAL

PUSHD "%~dp0.."

IF ["%MSYS2_ROOT%"] == [""] (
    IF EXIST "C:\msys64\ucrt64\bin\dot.exe" SET "PATH=C:\msys64\ucrt64\bin;%PATH%"
) ELSE (
    IF EXIST "%MSYS2_ROOT%\ucrt64\bin\dot.exe" SET "PATH=%MSYS2_ROOT%\ucrt64\bin;%PATH%"
)
IF EXIST "%ProgramFiles%\Graphviz\bin\dot.exe" SET "PATH=%ProgramFiles%\Graphviz\bin;%PATH%"
IF EXIST "%ProgramFiles(x86)%\Graphviz\bin\dot.exe" SET "PATH=%ProgramFiles(x86)%\Graphviz\bin;%PATH%"

WHERE doxygen >NUL 2>&1
IF ERRORLEVEL 1 (
    ECHO ERROR: doxygen not found on PATH. Install Doxygen and retry.
    POPD
    EXIT /B 1
)

WHERE dot >NUL 2>&1
IF ERRORLEVEL 1 (
    ECHO ERROR: Graphviz dot.exe not found on PATH. Install Graphviz and retry.
    POPD
    EXIT /B 1
)
dot -V
IF ERRORLEVEL 1 (
    ECHO ERROR: Graphviz dot.exe could not be started.
    POPD
    EXIT /B 1
)

ECHO Generating documentation with Doxygen...
doxygen Doxyfile
IF ERRORLEVEL 1 (
    ECHO ERROR: Doxygen failed.
    POPD
    EXIT /B 1
)

IF EXIST "doc\html\index.html" (
    ECHO Documentation: doc\html\index.html
) ELSE (
    ECHO WARNING: doc\html\index.html not found.
)

POPD
EXIT /B 0
