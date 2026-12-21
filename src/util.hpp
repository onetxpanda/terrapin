#ifndef _UTIL_H_
#define _UTIL_H_

#include <linux/videodev2.h>
#include <QDir>
#include <QStringList>

void glCheck(const char *source);
void eglCheck(const char *source);

void print_v4l2_buffer(v4l2_buffer *buf, const char *location);
void print_v4l2_capabilities(struct v4l2_capability cap);

QDir getRuntimeDir();

void setHeadlessMode(bool headless);
bool isHeadlessMode();
bool isRaspberryPi();

void installDiagnosticLogHandler();
QStringList getRecentLogLines(int maxLines = 80);

#endif
