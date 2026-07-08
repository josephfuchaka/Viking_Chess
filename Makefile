# Viking Chess — raylib + SQLCipher + CEGUI (ucrt64 static)
CXX        := C:/msys64/ucrt64/bin/g++
WINDRES    := C:/msys64/ucrt64/bin/windres
RAYLIB     := D:/raylib-6.0/build/ucrt64-static
SQLCIPHER  := C:/msys64/ucrt64
CEGUI      := D:/PROJECTS/GRAPHICS/cegui-0.8.7
CEGUI_BUILD := $(CEGUI)/build/ucrt64-static-opengl3
FFMPEG     := D:/PROJECTS/FFMPEG/dist

CXXFLAGS := -std=c++17 -Wall -Wextra -DCEGUI_STATIC \
            -I$(RAYLIB)/include \
            -I$(SQLCIPHER)/include/sqlcipher \
            -I$(CEGUI)/cegui/include \
            -I$(CEGUI_BUILD)/cegui/include \
            -IC:/msys64/ucrt64/include/freetype2 \
            -I$(FFMPEG)/include \
            -DSQLITE_HAS_CODEC

CEGUI_LIBS := \
	$(CEGUI_BUILD)/lib/libCEGUIFreeImageImageCodec_Static.a

LDFLAGS  := -L$(RAYLIB)/lib -L$(SQLCIPHER)/lib -L$(FFMPEG)/lib \
            -mwindows -static \
            -lraylib \
            -Wl,--start-group \
            $(CEGUI_BUILD)/lib/libCEGUIBase-0_Static.a \
            $(CEGUI_BUILD)/lib/libCEGUIOpenGLRenderer-0_Static.a \
            $(CEGUI_BUILD)/lib/libCEGUICoreWindowRendererSet_Static.a \
            $(CEGUI_BUILD)/lib/libCEGUIExpatParser_Static.a \
            $(CEGUI_BUILD)/lib/libCEGUITGAImageCodec_Static.a \
            -Wl,--end-group \
            -lepoxy -lfreetype -lexpat -lbz2 -lpng16 -lbrotlidec -lbrotlicommon \
            -lharfbuzz -lgraphite2 -ldwrite -lole32 -luuid -lrpcrt4 \
            -Wl,-Bdynamic -lavformat -lavcodec -lswscale -lswresample -lavutil -Wl,-Bstatic -lsqlcipher -lcrypto -lz -lws2_32 -lcrypt32 -ladvapi32 \
            -lopengl32 -lgdi32 -lwinmm -luser32 -lcomdlg32 -lpthread \
            -static-libgcc -static-libstdc++

DEBUG_FLAGS   := -g -O0
RELEASE_FLAGS := -O2 -s

TARGET := bin/viking_chess.exe
SRC    := main.cpp database.cpp paths.cpp system_log.cpp win_dialog.cpp game_types.cpp cegui_app.cpp video_recorder.cpp

.PHONY: all debug release clean dirs

all: debug

dirs:
	@mkdir -p bin obj

obj/resources.o: resources.rc
	$(WINDRES) resources.rc -O coff -o obj/resources.o

debug: dirs obj/resources.o
	$(CXX) $(SRC) obj/resources.o -o $(TARGET) $(CXXFLAGS) $(DEBUG_FLAGS) $(LDFLAGS)

release: dirs obj/resources.o
	$(CXX) $(SRC) obj/resources.o -o $(TARGET) $(CXXFLAGS) $(RELEASE_FLAGS) $(LDFLAGS)

clean:
	rm -f $(TARGET) obj/resources.o
