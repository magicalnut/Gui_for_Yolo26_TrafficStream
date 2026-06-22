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
