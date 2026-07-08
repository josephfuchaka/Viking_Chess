@echo off
setlocal
set CXX=C:\msys64\ucrt64\bin\g++.exe
set ROOT=%~dp0..
set CEGUI_BUILD=D:\PROJECTS\GRAPHICS\cegui-0.8.7\build\ucrt64-static-opengl3
set WINDRES=C:\msys64\ucrt64\bin\windres.exe

if not exist "%ROOT%\bin" mkdir "%ROOT%\bin"
if not exist "%ROOT%\obj" mkdir "%ROOT%\obj"

"%WINDRES%" "%ROOT%\resources.rc" -O coff -o "%ROOT%\obj\resources.res"

"%CXX%" ^
  "%ROOT%\main.cpp" "%ROOT%\database.cpp" "%ROOT%\paths.cpp" "%ROOT%\system_log.cpp" ^
  "%ROOT%\win_dialog.cpp" "%ROOT%\game_types.cpp" "%ROOT%\cegui_app.cpp" "%ROOT%\video_recorder.cpp" ^
  "%ROOT%\obj\resources.res" ^
  -o "%ROOT%\bin\viking_chess.exe" ^
  -std=c++17 -Wall -DCEGUI_STATIC -DSQLITE_HAS_CODEC ^
  -ID:/raylib-6.0/build/ucrt64-static/include ^
  -IC:/msys64/ucrt64/include/sqlcipher ^
  -ID:/PROJECTS/GRAPHICS/cegui-0.8.7/cegui/include ^
  -I%CEGUI_BUILD%/cegui/include ^
  -IC:/msys64/ucrt64/include/freetype2 ^
  -ID:/PROJECTS/FFMPEG/dist/include ^
  -LD:/raylib-6.0/build/ucrt64-static/lib -LC:/msys64/ucrt64/lib -LD:/PROJECTS/FFMPEG/dist/lib ^
  -mwindows -static -lraylib ^
  -Wl,--start-group ^
  %CEGUI_BUILD%/lib/libCEGUIBase-0_Static.a ^
  %CEGUI_BUILD%/lib/libCEGUIOpenGLRenderer-0_Static.a ^
  %CEGUI_BUILD%/lib/libCEGUICoreWindowRendererSet_Static.a ^
  %CEGUI_BUILD%/lib/libCEGUIExpatParser_Static.a ^
  %CEGUI_BUILD%/lib/libCEGUITGAImageCodec_Static.a ^
  -Wl,--end-group ^
  -lepoxy -lfreetype -lexpat -lbz2 -lpng16 -lbrotlidec -lbrotlicommon ^
  -lharfbuzz -lgraphite2 -ldwrite -lole32 -luuid -lrpcrt4 ^
  -Wl,-Bdynamic -lavformat -lavcodec -lswscale -lswresample -lavutil -Wl,-Bstatic -lsqlcipher -lcrypto -lz -lws2_32 -lcrypt32 -ladvapi32 ^
  -lopengl32 -lgdi32 -lwinmm -luser32 -lcomdlg32 -lpthread ^
  -static-libgcc -static-libstdc++ -g

if errorlevel 1 exit /b 1
echo Built: %ROOT%\bin\viking_chess.exe
