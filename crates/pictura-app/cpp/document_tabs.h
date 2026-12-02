#pragma once

#include <QtWidgets/QWidget>

class QResizeEvent;
class QScrollArea;
class QStackedWidget;
class QTabBar;

namespace pictura {

class DocumentTabBar;

class DocumentTabs : public QWidget {
    Q_OBJECT
public:
    explicit DocumentTabs(QWidget* parent = nullptr);

    QTabBar* tabBar() const;
    int count() const;
    int addTab(QWidget* page, const QString& text);
    int insertTab(int index, QWidget* page, const QString& text);
    void removeTab(int index);
    int indexOf(const QWidget* page) const;
    QWidget* widget(int index) const;
    int currentIndex() const;
    void setCurrentIndex(int index);
    QString tabText(int index) const;
    void setTabText(int index, const QString& text);
    void setTabToolTip(int index, const QString& text);
    void setTabsClosable(bool value);
    void setMovable(bool value);
    void setDocumentMode(bool value);
    void beginTabPaintCaptureForTest();
    QString paintedTabTextForTest(int index) const;
    void refreshTabLayout();

signals:
    void currentChanged(int index);

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;

private:
    void scheduleLayout();
    void layoutTabs();
    void showCurrentTab();
    void movePage(int from, int to);

    QScrollArea* scroll_;
    DocumentTabBar* bar_;
    QStackedWidget* stack_;
    bool layoutPending_ = false;
    bool layoutAgain_ = false;
    bool revealPending_ = false;
};

} // namespace pictura
