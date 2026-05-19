#include "mainwindow.h"
#include "ui_mainwindow.h"

#include <QProcess>
#include <QTreeWidget>
#include <QDebug>
#include <QString>
#include <QMessageBox>
#include <QStringList>
#include <QRegExp>


MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
{
    ui->setupUi(this);
    m_process = new QProcess(this);
    m_model = new QStandardItemModel(this);

    m_model->setHorizontalHeaderLabels({"File/Document"});            // Dat tieu de cho cot
    ui->treeView->setModel(m_model);
    ui->treeView->setEditTriggers(QAbstractItemView::NoEditTriggers); // khong cho sua truc tiep

    m_process->setProcessChannelMode(QProcess::MergedChannels);

    connect(m_process, &QProcess::readyReadStandardOutput, this, &MainWindow::onReadyRead);
    connect(ui->btnConnect, &QPushButton::clicked, this, &MainWindow::connectSftp);     //Khi nhan nut Connect goi ham connectSftp
    connect(m_process, &QProcess::errorOccurred, this, &MainWindow::onProcessError);
    connect(ui->treeView, &QTreeView::clicked, this, &MainWindow::on_treeView_clicked);

    //
    m_player = new QMediaPlayer(this);
    m_videoWidget = new QVideoWidget(ui->groupBoxVideo);
    m_videoWidget->setGeometry(5, 25, ui->groupBoxVideo->width()-10, ui->groupBoxVideo->height()-30);
    m_videoWidget->hide();

    // QUAN TRỌNG: phải gọi dòng này
    m_player->setVideoOutput(m_videoWidget);

    // Bắt lỗi để debug
    connect(m_player, &QMediaPlayer::mediaStatusChanged, this, [this](QMediaPlayer::MediaStatus status){
        ui->txtLog->appendPlainText("[Status]: " + QString::number(status));
    });
    connect(m_player, QOverload<QMediaPlayer::Error>::of(&QMediaPlayer::error), this, [this](){
        ui->txtLog->appendPlainText("[Player Error]: " + m_player->errorString());
    });

}

MainWindow::~MainWindow()
{
    delete ui;
}

void MainWindow::connectSftp()
{
    if (m_process->state() == QProcess::Running){       // Neu co Process chay truoc
        m_process->terminate();                         // Xoa no di, dam bao khong chong cheo

    }

    QString host = ui->txtHost->text().trimmed();       // Lay du lieu duoc nhap boi user trong lineEdit
    QString user = ui->txtUser->text().trimmed();
    QString pass = ui->txtPassword->text().trimmed();
    QString port = ui->txtPort->text().trimmed();


    QStringList args;                                   //
    args << "-p" << pass                                // Truyen mat khau cho sshpass
         << "sftp"                                      // sshpass goi chuong trinh sftp
         << "-o" << "StrictHostKeyChecking=no"          // Bo qua xac thuc dau bang tay (Y/N)
         << "-P" << port                                // Cong ket noi
         << QString("%1@%2").arg(user, host);           // Tao chuoi dang "username@ip"

    ui->txtLog->appendPlainText("Connecting...");       // Hien thi
    m_process->start("sshpass", args);                  // Thuc thi lenh tren terminal

    if (!m_process->waitForStarted()){
        ui->txtLog->appendPlainText("Error: sshpass not found");
    }
    else {
        ui->txtLog->appendPlainText("Dang ket noi");
        sendCommand("ls -l");                           // Thuc hien hien thi danh sach thu muc

    }

}

void MainWindow::onReadyRead()
{
    QByteArray data = m_process->readAllStandardOutput();       // Doc tat ca du lieu tu sftp tra ve
    QString output = QString::fromUtf8(data);

    ui->txtLog->appendPlainText(output);                        // Hien thi

    // Xu ly du lieu de dua vao TreeWidget, Moi file du lieu thi de mot dong
    // QStringList lines = output.split("\n", QString::SplitBehavior());
    // for (const QString &line : lines) {                         // Kierm tra tung dong trong danh sach
    //     QString cleanLine = line.trimmed();
    //     if (line.contains("sftp>") || line.contains("Connected to ")) continue;    // Bo qua dong nay

    //     QStandardItem *item = new QStandardItem(cleanLine);

    //     m_model->appendRow(item);

    //     if (!line.contains("psftp>")){
    //         QTreeWidgetItem *item = new QTreeWidgetItem(ui->treeFiles);     // Tao mot dong moi hien thi tren UI
    //         item->setText(0, line.trimmed());                   // Gan Ten file vao cot dau tien cua dong
    //     }

    //     if(cleanLine.contains("[DIR]") ||cleanLine.endsWith("/")){
    //         item->setIcon(style()->standardIcon(QStyle::SP_DirIcon));
    //     }
    //     else {
    //         item->setIcon(style()->standardIcon(QStyle::SP_FileIcon));

    //     }
    // }
    QStringList lines = output.split("\n");
    for (const QString &line : lines) {
        QString clean = line.trimmed();
        if (clean.isEmpty())                continue;
        if (clean.contains("sftp>"))        continue;
        if (clean.contains("Connected to")) continue;
        if (clean.contains("Fetching"))     continue;
        if (clean.startsWith("ls") || clean.startsWith("get")) continue;

        // ls -l: cột đầu là permission (drwxr... hoặc -rwxr...)
        bool isDir = clean.startsWith("d");

        // Lấy tên file: phần cuối cùng sau khoảng trắng
        QString name = clean.split(QRegExp("\\s+")).last().trimmed();
        if (name.isEmpty()) continue;

        QStandardItem *item = new QStandardItem(name);
        if (isDir) {
            item->setIcon(style()->standardIcon(QStyle::SP_DirIcon));
            item->setData("dir", Qt::UserRole);   // đánh dấu là thư mục
        } else {
            item->setIcon(style()->standardIcon(QStyle::SP_FileIcon));
            item->setData("file", Qt::UserRole);  // đánh dấu là file
        }
        m_model->appendRow(item);
    }


    if (!m_tempVideoPath.isEmpty() && output.contains("Fetching")) {
        // ui->txtLog->appendPlainText("Tải xong! Bắt đầu phát...");
        // playVideo(m_tempVideoPath);
        // m_tempVideoPath = "";
        QString pathToPlay = m_tempVideoPath; // capture ngay lúc này
        m_tempVideoPath = "";                 // reset sớm để tránh trigger lại

        QTimer::singleShot(800, this, [this, pathToPlay]() {
            if (QFile::exists(pathToPlay)) {
                ui->txtLog->appendPlainText("Phát: " + pathToPlay);
                playVideo(pathToPlay);
            } else {
                ui->txtLog->appendPlainText("Lỗi: File không tồn tại: " + pathToPlay);
            }
        });
    }

}

void MainWindow::onProcessError(QProcess::ProcessError error)
{

}

void MainWindow::sendCommand(QString cmd)
{
    if (m_process->state() == QProcess::Running){
        m_process->write((cmd + "\n").toUtf8());            // Thuc hien lenh tren terminal

    }
}

void MainWindow::on_btnRefresh_clicked()
{
    // ui->treeFiles->clear();         // xoa nhung gi da hien thi
    // m_model->removeRows(0, m_model->rowCount());
    // sendCommand("ls -1");           // Liet ke moi file mot dong
    if (m_currentPath != ".") {
        int lastSlash = m_currentPath.lastIndexOf("/");
        m_currentPath = (lastSlash > 0) ? m_currentPath.left(lastSlash) : ".";
    }
    ui->txtLog->appendPlainText("Thư mục hiện tại: " + m_currentPath);
    m_model->removeRows(0, m_model->rowCount());

    sendCommand(QString("cd \"%1\"").arg(m_currentPath));
    QTimer::singleShot(300, this, [this](){
        m_model->removeRows(0, m_model->rowCount());
        sendCommand("ls -l");
    });
}

void MainWindow::playVideo(QString localPath)
{

    if (!QFile::exists(localPath)) {
        ui->txtLog->appendPlainText("Lỗi: File không tồn tại: " + localPath);
        return;
    }
    m_player->stop();
    m_player->setMedia(QUrl::fromLocalFile(localPath));
    m_videoWidget->setVisible(true);
    m_videoWidget->show();
    m_player->play();
    ui->txtLog->appendPlainText("play() đã gọi");
}

void MainWindow::on_treeView_clicked(const QModelIndex &index)
{
    // QString filename = index.data().toString();     // lay ten file du lieu duoc click
    // QString fullPath = "home/vboxuser/" + filename;

    // // QString type = index.data(Qt::UserRole).toString();

    // QString localPath = QDir::homePath() + "/Downloads/" + filename;
    // ui->txtLog->appendPlainText("Dang tai");
    // // sendCommand(QString("get \"%1\" \"%2\"").arg(filename).arg(localPath));
    // QString sftpCmd = QString("get \"%1\" \"%2\"").arg(filename).arg(localPath);
    // sendCommand(sftpCmd);
    // ui->txtLog->appendPlainText("Dang chon file:" + filename);

    // m_tempVideoPath = localPath; // Lưu lại đường dẫn local

    QString name = index.data().toString().trimmed();
    QString type = index.data(Qt::UserRole).toString();

    if (name.isEmpty()) return;

    if (type == "dir") {
        // Navigate vào thư mục
        m_currentPath = m_currentPath + "/" + name;
        ui->txtLog->appendPlainText("Vào thư mục: " + m_currentPath);


        sendCommand(QString("cd \"%1\"").arg(m_currentPath));
        QTimer::singleShot(300, this, [this](){
            m_model->removeRows(0, m_model->rowCount());
            sendCommand("ls -l");
        });

        return;
    }

    if (type == "file") {
        if (!m_tempVideoPath.isEmpty()) return; // đang tải

        // Chỉ xử lý file video
        if (!name.endsWith(".mp4",  Qt::CaseInsensitive) &&
            !name.endsWith(".avi",  Qt::CaseInsensitive) &&
            !name.endsWith(".mkv",  Qt::CaseInsensitive) &&
            !name.endsWith(".mov",  Qt::CaseInsensitive)) {
            ui->txtLog->appendPlainText("Không phải file video: " + name);
            return;
        }

        QString remotePath = m_currentPath + "/" + name;
        QString localPath  = QDir::homePath() + "/Downloads/" + name;

        // Nếu file đã tồn tại → phát luôn, không tải lại
        if (QFile::exists(localPath)) {
            ui->txtLog->appendPlainText("File đã có, phát luôn: " + name);
            playVideo(localPath);
            return;
        }

        // Chưa có → tải về rồi phát
        m_tempVideoPath = localPath;
        QString cmd = QString("get \"%1\" \"%2\"").arg(remotePath, localPath);
        ui->txtLog->appendPlainText("Đang tải: " + name);
        sendCommand(cmd);
    }



//


}

void MainWindow::processVideoDownload(QString fileName)
{
    QString localPath = QDir::homePath() + "~/home/vboxuser/Downloads/" + fileName;
    ui->txtLog->appendPlainText("Dang tai");
    sendCommand(QString("get \%1\" \"%2\"").arg(fileName).arg(localPath));
}


void MainWindow::on_treeView_doubleClicked(const QModelIndex &index)
{
    QString fileName = index.data().toString();
    QString type = index.data(Qt::UserRole).toString();

    if(type == "file"){
        processVideoDownload(fileName);
    }
}
