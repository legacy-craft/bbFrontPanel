CXX       = x86_64-w64-mingw32-g++
WINDRES   = x86_64-w64-mingw32-windres
CXXFLAGS ?= -O2 -Wall -Wextra -std=c++17 -DUNICODE -D_UNICODE
LDFLAGS  ?= -mwindows -static -static-libgcc -static-libstdc++ -lgdi32 -lshell32 -lpsapi -lcomdlg32 -lgdiplus -lole32 -luuid -lcomctl32

TARGET   := bbFrontPanel.exe
SRC      := bbFrontPanel.cpp
RC       := bbFrontPanel.rc
RES      := bbFrontPanel.res

.PHONY: all clean

all: $(TARGET)

$(RES): $(RC) bbFrontPanel.manifest bbFrontPanel.ico
	$(WINDRES) $(RC) -O coff -o $(RES)

$(TARGET): $(SRC) $(RES)
	$(CXX) $(CXXFLAGS) $(SRC) $(RES) -o $(TARGET) $(LDFLAGS)

clean:
	rm -f $(RES) $(TARGET)
