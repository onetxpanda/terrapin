#ifndef WEB_H
#define WEB_H

#include <QObject>

class Web : public QObject
{
    Q_OBJECT

public:
    explicit Web(QObject *parent = nullptr);
    ~Web();

public Q_SLOTS:
    void serve();

private:
    Q_DISABLE_COPY(Web)
};

#endif // WEB_H
