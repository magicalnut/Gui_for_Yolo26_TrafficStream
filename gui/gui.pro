#-------------------------------------------------
#
# Project created by QtCreator 2026-06-22T11:31:16
#
#-------------------------------------------------

QT       += core gui

greaterThan(QT_MAJOR_VERSION, 4): QT += widgets

TARGET = gui
TEMPLATE = app

CONFIG += c++23

# MSVC 强制 UTF-8 编码（处理中文 QStringLiteral）
win32: QMAKE_CXXFLAGS += /utf-8

# OpenCV — vcpkg 静态链接 + 动态CRT，匹配Qt (/MD)
# 安装命令: vcpkg install opencv4:x64-windows-static-md --x-install-root=P:/vcpkg-static-md
win32 {
    VCPKG_ROOT = P:/vcpkg-static-md/x64-windows-static-md
    INCLUDEPATH += $$VCPKG_ROOT/include/opencv4 \
                   $$VCPKG_ROOT/include
    LIBS += -L$$VCPKG_ROOT/lib \
            -lopencv_core4 \
            -lopencv_videoio4 \
            -lopencv_imgproc4 \
            -lopencv_imgcodecs4 \
            -ljpeg \
            -lturbojpeg \
            -llibpng16 \
            -ltiff \
            -llzma \
            -lzs \
            -llibwebp \
            -llibwebpdecoder \
            -llibwebpdemux \
            -llibwebpmux \
            -llibsharpyuv
}
unix {
    CONFIG += link_pkgconfig
    PKGCONFIG += opencv4
}

# The following define makes your compiler emit warnings if you use
# any feature of Qt which as been marked as deprecated (the exact warnings
# depend on your compiler). Please consult the documentation of the
# deprecated API in order to know how to port your code away from it.
DEFINES += QT_DEPRECATED_WARNINGS

SOURCES += main.cpp\
        mainwindow.cpp \
    protocol.cpp \
    pythonmanager.cpp \
    frameview.cpp \
    statspanel.cpp \
    controlpanel.cpp

HEADERS  += mainwindow.h \
    protocol.h \
    pythonmanager.h \
    frameview.h \
    statspanel.h \
    controlpanel.h
