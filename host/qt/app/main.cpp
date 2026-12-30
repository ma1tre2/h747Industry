#include <QApplication>
#include <QFile>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QVBoxLayout>
#include "heartbeat.h"

static int selfTest()
{
    char encoded[HEARTBEAT_CAPACITY];
    Heartbeat out{};
    for (const auto &f : {Heartbeat{1000, 3, true}, Heartbeat{0, 0, false},
                          Heartbeat{UINT32_MAX, UINT32_MAX, false}}) {
        heartbeat_encode(encoded, f);
        if (!heartbeat_decode(encoded, &out) || out.tick != f.tick ||
            out.beat != f.beat || out.running != f.running) return 1;
    }
    if (!heartbeat_decode("[CM7] tick=33000 beat=67 RUN", &out) ||
        out.tick != 33000 || out.beat != 67 || !out.running) return 2;
    for (const char *s : {"", "[CM7] tick=1 beat= RUN", "[CM7] tick=1 beat=2 RUNX",
                          "[CM7] tick=4294967296 beat=1 RUN", "[BOOT] h747Industry"})
        if (heartbeat_decode(s, &out)) return 3;
    return 0;
}

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    if (app.arguments().contains("--self-test")) return selfTest();
    QWidget window;
    window.setWindowTitle("h747Industry  |  串口记录");
    window.resize(820, 540);
    window.setStyleSheet(
        "QWidget {background:#101b29;color:#e7effb;font:10pt 'Microsoft YaHei UI';}"
        "QLabel#title {font-size:21pt;font-weight:bold;}"
        "QLabel#summary {background:#1c3046;padding:14px;border-radius:6px;color:#79e1cc;}"
        "QPlainTextEdit {background:#0a121f;border:1px solid #34485e;border-radius:6px;"
        "padding:10px;font:11pt Consolas;selection-background-color:#306294;}"
        "QPushButton {background:#25425e;border-radius:5px;padding:8px 16px;}"
        "QPushButton:hover {background:#335776;}");
    auto *layout = new QVBoxLayout(&window);
    layout->setContentsMargins(24, 22, 24, 22);
    layout->setSpacing(14);
    auto *header = new QHBoxLayout;
    auto *title = new QLabel("CM7 心跳监测");
    title->setObjectName("title");
    header->addWidget(title);
    header->addStretch();
    header->addWidget(new QLabel("STM32H747I-DISCO   /   离线分析"));
    layout->addLayout(header);
    auto *summary = new QLabel("等待串口记录");
    summary->setObjectName("summary");
    summary->setWordWrap(true);
    layout->addWidget(summary);
    auto *box = new QPlainTextEdit;
    box->setPlaceholderText("在此粘贴 ChipVerse 串口输出，或打开日志文件");
    layout->addWidget(box, 1);
    auto *actions = new QHBoxLayout;
    auto *count = new QLabel("已识别 0 条心跳");
    actions->addWidget(count);
    actions->addStretch();
    auto *clear = new QPushButton("清空");
    auto *open = new QPushButton("打开日志");
    actions->addWidget(clear);
    actions->addWidget(open);
    layout->addLayout(actions);
    QObject::connect(clear, &QPushButton::clicked, box, &QPlainTextEdit::clear);
    QObject::connect(open, &QPushButton::clicked, &window, [&] {
        const auto path = QFileDialog::getOpenFileName(&window, "选择串口记录", {},
                                                        "日志 (*.log *.txt);;所有文件 (*)");
        if (path.isEmpty()) return;
        QFile file(path);
        if (!file.open(QIODevice::ReadOnly) || file.size() > 2 * 1024 * 1024) {
            QMessageBox::warning(&window, "无法读取", "请选择可读取且不超过 2 MiB 的文本文件。");
            return;
        }
        box->setPlainText(QString::fromUtf8(file.readAll()));
    });
    QObject::connect(box, &QPlainTextEdit::textChanged, &window, [&] {
        Heartbeat latest{};
        int good = 0, stalled = 0, bad = 0;
        for (const auto &line : box->toPlainText().split('\n')) {
            if (!line.startsWith("[CM7]")) continue;
            auto bytes = line.toUtf8();
            if (bytes.contains('\0') || !heartbeat_decode(bytes.constData(), &latest)) {
                ++bad;
                continue;
            }
            ++good;
            if (!latest.running) ++stalled;
        }
        summary->setText(good ? QString("最后一帧     %1       Tick   %2       心跳计数   %3")
                         .arg(latest.running ? "RUN" : "STALLED").arg(latest.tick).arg(latest.beat)
                         : "等待有效的 CM7 心跳记录");
        count->setText(QString("已识别 %1 条心跳    停滞 %2 条    格式错误 %3 条")
                       .arg(good).arg(stalled).arg(bad));
    });
    window.show();
    return app.exec();
}
