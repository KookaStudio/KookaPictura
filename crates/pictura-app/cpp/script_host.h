#pragma once

#include <QtCore/QObject>
#include <QtCore/QPointer>
#include <QtCore/QProcess>
#include <QtCore/QQueue>
#include <QtCore/QSet>
#include <QtCore/QTimer>

class QMenu;

namespace pictura {

class ActionsEngine;
class PictureView;
class PicturaMainWindow;

class ScriptHost final : public QObject {
    Q_OBJECT

public:
    ScriptHost(PicturaMainWindow& frame, ActionsEngine& actions);
    ~ScriptHost() override;

    void populateMenu(QMenu& menu);
    void browse();
    void showEvents();
    void queueEvent(const QString& event, PictureView* view);
    void cancel();
    bool runFile(const QString& path);

Q_SIGNALS:
    void finished(const QString& error);

private:
    struct Binding {
        QString event;
        QString path;
        QByteArray digest;
        QString actionSet;
    };
    struct NamedAction {
        QString set;
        QString name;
        int count;
        QByteArray digest;
    };
    struct Event {
        Binding binding;
        QPointer<PictureView> view;
        QString state;
        quint64 batch;
    };

    bool run(const QString& path, const QByteArray& source, PictureView* target);
    void readReply();
    void complete(const QString& processError);
    void dispatch();
    void advanceBatch(quint64 batch, PictureView& view, const QString& before);
    void saveBindings();
    void forgetApproval(const Binding& binding);
    void actionsChanged();
    QList<NamedAction> namedActions() const;
    static QByteArray readSource(const QString& path);
    static QString selectScript(QWidget* parent);

    PicturaMainWindow& frame_;
    ActionsEngine& actions_;
    QProcess process_;
    QTimer deadline_;
    QByteArray input_;
    QByteArray reply_;
    QString processError_;
    QString initialState_;
    QString label_;
    QPointer<PictureView> target_;
    bool running_ = false;
    bool hadTarget_ = false;
    quint64 nextBatch_ = 0;
    quint64 runningBatch_ = 0;
    QList<Binding> bindings_;
    QSet<QByteArray> availableActions_;
    QQueue<Event> events_;
    QStringList installed_;
};

} // namespace pictura
