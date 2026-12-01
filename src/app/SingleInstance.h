#pragma once

#include <QLocalServer>
#include <QObject>
#include <QString>

// Makes sure only one TimerTool process runs. The first process listens on a local
// (named-pipe / unix) socket; a later process asks it to show its window and exits.
class SingleInstance : public QObject
{
    Q_OBJECT

public:
    explicit SingleInstance(const QString &name, QObject *parent = nullptr);

    // Returns true when this process is the first instance and now owns the server.
    // Returns false after it told the running instance to show its window.
    [[nodiscard]] bool becomePrimary();

signals:
    void showRequested();

private:
    void acceptConnection();

    const QString m_name;
    QLocalServer m_server;
};
