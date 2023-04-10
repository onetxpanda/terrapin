#ifndef _CVDETECTION_H_
#define _CVDETECTION_H_

#include <QObject>
#include <QDebug>

class CVDetection : public QObject {
    Q_OBJECT

public:
    explicit CVDetection(QObject *parent = nullptr);

    ~CVDetection() {
        qDebug() << "CVDetection::~CVDetection()";
    }

public Q_SLOTS:
    void handleCvBuffer(QByteArray cvBuffer);

private:

};

#endif // _CVDETECTION_H_
