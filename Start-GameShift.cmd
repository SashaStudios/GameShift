@echo off
setlocal
chcp 65001 >nul
pushd "%~dp0" || exit /b 1
if exist "GameShift.exe" goto portable
where cmake.exe >nul 2>&1 && goto build
set "vswhere=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%vswhere%" goto missing
for /f "usebackq delims=" %%i in (`"%vswhere%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "vs=%%i"
if not defined vs goto missing
set "PATH=%vs%\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin;%PATH%"
where cmake.exe >nul 2>&1 || goto missing
:build
echo Собираю GameShift для Windows x64...
cmake -S . -B build-preview -A x64 -DBUILD_TESTING=ON || goto error
cmake --build build-preview --config Release --parallel || goto error
ctest --test-dir build-preview -C Release --output-on-failure --no-tests=error || goto error
if not exist "build-preview\Release\GameShift.exe" goto error
start "" "build-preview\Release\GameShift.exe"
goto done
:portable
start "" "GameShift.exe"
:done
popd
exit /b 0
:missing
echo Для исходников нужны Visual Studio 2022 с компонентом «Разработка классических приложений на C++», Windows SDK и CMake.
echo Если скачали готовый архив, распакуйте его целиком и откройте GameShift.exe.
goto fail
:error
echo Не удалось собрать программу или пройти тесты. Сохраните текст ошибки выше.
:fail
pause
popd
exit /b 1
