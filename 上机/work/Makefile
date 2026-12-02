# Makefile for MinGW-w64 (Windows)
CXX      := g++
CC       := gcc
AR       := ar

CXXFLAGS := -std=c++17 -O2 -Wall -Wextra -Wno-unused-parameter -Iinclude -Ithird_party/glad/include -Ithird_party/glfw/include -Ithird_party/glm
CFLAGS   := -O2 -D_GLFW_WIN32 -DUNICODE -D_UNICODE -Ithird_party/glfw/include -Ithird_party/glfw/src
LDFLAGS  := -Lbuild -lglfw3 -lopengl32 -lgdi32 -luser32 -lshell32 -lwinmm

GLFW_SRCS := \
	third_party/glfw/src/context.c \
	third_party/glfw/src/init.c \
	third_party/glfw/src/input.c \
	third_party/glfw/src/monitor.c \
	third_party/glfw/src/platform.c \
	third_party/glfw/src/vulkan.c \
	third_party/glfw/src/window.c \
	third_party/glfw/src/egl_context.c \
	third_party/glfw/src/osmesa_context.c \
	third_party/glfw/src/null_init.c \
	third_party/glfw/src/null_monitor.c \
	third_party/glfw/src/null_window.c \
	third_party/glfw/src/null_joystick.c \
	third_party/glfw/src/win32_module.c \
	third_party/glfw/src/win32_time.c \
	third_party/glfw/src/win32_thread.c \
	third_party/glfw/src/win32_init.c \
	third_party/glfw/src/win32_joystick.c \
	third_party/glfw/src/win32_monitor.c \
	third_party/glfw/src/win32_window.c \
	third_party/glfw/src/wgl_context.c

GLFW_OBJS := $(patsubst third_party/glfw/src/%.c,build/obj/glfw/%.c.o,$(GLFW_SRCS))

APP_SRCS := \
	src/main.cpp \
	src/MazeGenerator.cpp \
	src/SceneBuilder.cpp \
	src/Physics.cpp \
	src/ProceduralTextures.cpp \
	src/Minimap.cpp \
	src/HudRenderer.cpp

APP_OBJS := $(patsubst src/%.cpp,build/obj/%.o,$(APP_SRCS))
TARGET   := build/backrooms.exe

.PHONY: all clean run

all: $(TARGET)

build/obj/glfw/%.c.o: third_party/glfw/src/%.c
	@if not exist build\obj\glfw mkdir build\obj\glfw
	$(CC) $(CFLAGS) -c $< -o $@

build/libglfw3.a: $(GLFW_OBJS)
	$(AR) rcs $@ $^

build/obj/glad.o: third_party/glad/src/glad.c
	@if not exist build\obj mkdir build\obj
	$(CC) -O2 -Ithird_party/glad/include -c $< -o $@

build/obj/%.o: src/%.cpp
	@if not exist build\obj mkdir build\obj
	$(CXX) $(CXXFLAGS) -c $< -o $@

$(TARGET): $(APP_OBJS) build/obj/glad.o build/libglfw3.a
	$(CXX) $(APP_OBJS) build/obj/glad.o -o $@ $(LDFLAGS)

run: $(TARGET)
	$(TARGET)

clean:
	@if exist build rmdir /s /q build
