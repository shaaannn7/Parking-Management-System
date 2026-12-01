CXX := g++
CXXFLAGS := -std=c++20 -Wall -Wextra -Wpedantic -Werror -Iinclude
SAN_FLAGS := -fsanitize=address,undefined -g

CORE_SRCS := src/LinkedList.cpp src/Stack.cpp src/Queue.cpp src/SearchSort.cpp src/ParkingSystem.cpp
APP_BIN := parking_app
GUI_BIN := parking_gui
TEST_BIN := test_runner

QT_CFLAGS := -DQT_NO_KEYWORDS $(shell pkg-config --cflags Qt6Widgets)
QT_LIBS := $(shell pkg-config --libs Qt6Widgets)

.PHONY: all cli gui test test-gui check clean run run-gui

all: $(APP_BIN) $(GUI_BIN)

cli: $(APP_BIN)

gui: $(GUI_BIN)

$(APP_BIN): $(CORE_SRCS) src/main.cpp
	$(CXX) $(CXXFLAGS) $(CORE_SRCS) src/main.cpp -o $(APP_BIN)

$(GUI_BIN): $(CORE_SRCS) src/gui_main.cpp
	$(CXX) $(CXXFLAGS) $(QT_CFLAGS) $(CORE_SRCS) src/gui_main.cpp $(QT_LIBS) -o $(GUI_BIN)

$(TEST_BIN): $(CORE_SRCS) tests/test_parking.cpp
	$(CXX) $(CXXFLAGS) $(SAN_FLAGS) $(CORE_SRCS) tests/test_parking.cpp -o $(TEST_BIN)

test: $(TEST_BIN)
	./$(TEST_BIN)

test-gui: $(GUI_BIN)
	QT_QPA_PLATFORM=offscreen ./$(GUI_BIN) --smoke-test

check: test test-gui

run: $(APP_BIN)
	./$(APP_BIN)

run-gui: $(GUI_BIN)
	./$(GUI_BIN)

clean:
	rm -f $(APP_BIN) $(GUI_BIN) $(TEST_BIN) parking_data.txt test_parking_state.txt
