#include <QMetaType>
#include <QTextStream>
#include <QDebug>
#include <QDirIterator>
#include <QLoggingCategory>

// commonly used fix to avoid conflict between libcamera and Qt
#undef signals
#undef slots
#undef emit
#undef foreach

#include <libcamera/libcamera.h>

//#define USE_CV_STREAM
//#define USE_BLE_BRIDGE
//#define _TERRAPIN_GL_DEBUG
//#define _TERRAPIN_QT_PRIVATE
//#define _USE_RTMP_TIMESTAMPS

#include "constants.hpp"
