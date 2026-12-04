# zhihu_sailfish - native Sailfish OS (Silica) Zhihu reader
#
# Cross-compiled with the Sailfish SDK cross toolchain.
# Qt 5.6.3 / Silica, no bundled browser engine.

TARGET = zhihu_sailfish
CONFIG += sailfishapp

QT += quick qml network sql

SOURCES += \
    src/main.cpp \
    src/zse96.cpp \
    src/zhihuclient.cpp \
    src/zhihuimageprovider.cpp

HEADERS += \
    src/zse96.h \
    src/zhihuclient.h \
    src/zhihuimageprovider.h

OTHER_FILES += \
    qml/zhihu_sailfish.qml \
    qml/cover/CoverPage.qml \
    qml/pages/FeedPage.qml \
    qml/pages/SearchPage.qml \
    qml/pages/QuestionPage.qml \
    qml/pages/AnswerPage.qml \
    qml/pages/SettingsPage.qml \
    qml/pages/LoginWebPage.qml \
    qml/pages/WebBrowserPage.qml \
    qml/pages/ImageViewPage.qml \
    qml/components/FeedDelegate.qml \
    qml/components/CommentDelegate.qml \
    qml/components/RichBlockList.qml

DISTFILES += \
    qml/zhihu_sailfish.qml \
    qml/cover/CoverPage.qml \
    qml/pages/FeedPage.qml \
    qml/pages/SearchPage.qml \
    qml/pages/QuestionPage.qml \
    qml/pages/AnswerPage.qml \
    qml/pages/SettingsPage.qml \
    qml/pages/LoginWebPage.qml \
    qml/pages/WebBrowserPage.qml \
    qml/pages/ImageViewPage.qml \
    qml/components/FeedDelegate.qml \
    qml/components/CommentDelegate.qml \
    qml/components/RichBlockList.qml

SAILFISHAPP_ICONS = 86x86 108x108 128x128 172x172 256x256

INSTALLS += target