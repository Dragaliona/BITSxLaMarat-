TEMPLATE = bits
TARGET = bits

# Qt modules (core and gui are included by default; add widgets for UI)
QT += core gui widgets

# C and C++ language standards
CONFIG += c++17
QMAKE_CFLAGS += -std=c11 -Wall -Wextra
QMAKE_CXXFLAGS += -Wall -Wextra

# Put generated Makefile artifacts in build/ so the root stays clean
OBJECTS_DIR = build
MOC_DIR     = build
UI_DIR      = build
RCC_DIR     = build

# Automatically include all .c, .cc, and .h files in the root directory
SOURCES += $$files(*.c) $$files(*.cc)
HEADERS += $$files(*.h)
