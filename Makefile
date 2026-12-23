# 燈火守夜人 Lantern Keeper
# 在 MSYS2 UCRT64 或 Git Bash（PATH 含 /c/msys64/ucrt64/bin）下執行：
#   make          編譯
#   make run      編譯並執行
#   make test     編譯並執行不需要視窗的邏輯測試（FlowField、WaveScript、Cooldown、抽卡、存檔、對話檔）
#   make clean    清除

CXX      := g++
CXXFLAGS := -std=c++17 -Wall -Wextra -Wpedantic -g -Isrc
PKGS     := allegro-5 allegro_main-5 allegro_font-5 allegro_ttf-5 allegro_primitives-5 \
            allegro_image-5 allegro_audio-5 allegro_acodec-5
AL_CFLAGS := $(shell pkg-config --cflags $(PKGS))
AL_LIBS   := $(shell pkg-config --libs $(PKGS)) -limm32   # imm32：關掉遊戲視窗的中文輸入法

SRC    := $(wildcard src/*.cpp src/*/*.cpp)
OBJ    := $(patsubst src/%.cpp,build/%.o,$(SRC))
TARGET := LanternKeeper.exe

# 純邏輯（不依賴 Allegro）的檔案，給 make test 用
LOGIC_SRC := src/logic/FlowField.cpp src/logic/WaveScript.cpp src/logic/Upgrades.cpp \
             src/logic/SaveData.cpp src/logic/Dialogue.cpp

.PHONY: all run test clean

all: $(TARGET)

$(TARGET): $(OBJ)
	$(CXX) -o $@ $^ $(AL_LIBS)

build/%.o: src/%.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) $(AL_CFLAGS) -MMD -MP -c $< -o $@

run: $(TARGET)
	./$(TARGET)

test: build/test_logic.exe
	./build/test_logic.exe

build/test_logic.exe: tests/test_logic.cpp $(LOGIC_SRC)
	@mkdir -p build
	$(CXX) $(CXXFLAGS) -o $@ $^

clean:
	rm -rf build $(TARGET)

-include $(OBJ:.o=.d)
