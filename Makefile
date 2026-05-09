CXX = C:/mingw64/bin/g++.exe
CXXFLAGS = -std=c++17 -O2 -DSFML_STATIC
INCLUDES = -I"D:/SFML/include"
LDFLAGS = -L"D:/SFML/lib"
LIBS = -lsfml-graphics-s -lsfml-window-s -lsfml-system-s -lsfml-main \
       -lfreetype -lflac -logg -lvorbis -lvorbisenc -lvorbisfile \
       -lopengl32 -lwinmm -lgdi32 -lws2_32 \
       -static-libgcc -static-libstdc++
TARGET = chess.exe

$(TARGET): main.cpp chess.hpp engine.hpp nanosvg.h nanosvgrast.h
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(LDFLAGS) main.cpp -o $(TARGET) $(LIBS)

clean:
	del /f $(TARGET) 2>nul || rm -f $(TARGET)

.PHONY: clean
