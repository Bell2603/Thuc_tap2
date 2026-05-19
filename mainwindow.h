#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QProcess>
#include <QTreeView>
#include <QStandardItemModel>

#include <QMediaPlayer>
#include <QVideoWidget>
#include <QtMultimedia>
#include <QtMultimediaWidgets>
#include <QFile>
#include <QTextStream>


QT_BEGIN_NAMESPACE
namespace Ui { class MainWindow; }
QT_END_NAMESPACE

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    MainWindow(QWidget *parent = nullptr);
    ~MainWindow();

private slots:

    void connectSftp();
    void onReadyRead();
    void onProcessError(QProcess::ProcessError error);

    void on_btnRefresh_clicked();


    void playVideo(QString remotePath);

    void on_treeView_clicked(const QModelIndex &index);

    void processVideoDownload(QString fileName);


    void on_treeView_doubleClicked(const QModelIndex &index);

private:
    Ui::MainWindow *ui;

    QTreeView *treeView;
    QStandardItemModel *m_model;

    QProcess *m_process;
    void sendCommand(QString cmd);

    void parseDirectoryListing(const QString&output);

    QMediaPlayer *m_player;
    QVideoWidget *m_videoWidget;
    QString m_tempVideoPath;
    QString m_currentPath = ".";  // thư mục hiện tại trên SFTP





};
#endif // MAINWINDOW_H
