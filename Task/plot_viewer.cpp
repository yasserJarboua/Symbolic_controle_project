// Qt replacement for plot.py: runs the simulation (automata.exe, built from
// main.cpp) and draws Figure 6 and Figure 7 from its output.
//
//   plot_viewer                 run the simulation, then show both figures (tabs)
//   plot_viewer --save          run the simulation, write figure6.png and figure7.png
//   plot_viewer --keep-csv      keep the CSV files instead of deleting them
//
// automata.exe writes trajectories_fig6.csv / trajectories_fig7.csv; the viewer
// reads them into memory and then deletes them, so no CSV file is left behind.
//
// Needs only Qt Widgets. No Q_OBJECT / moc: signals are connected to lambdas.

#include <QApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QImage>
#include <QLabel>
#include <QMainWindow>
#include <QMap>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QProcess>
#include <QProgressBar>
#include <QPushButton>
#include <QStatusBar>
#include <QTabWidget>
#include <QTextStream>
#include <QVBoxLayout>
#include <QVector>
#include <QWidget>

#include <cmath>
#include <cstdio>
#include <functional>

#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#endif

// ---------------------------------------------------------------- data ----

struct Trajectory {
    int id = 0;
    QVector<QPointF> pts;  // (x1, x2); theta is not drawn
};

// Reads "traj_id,x1,x2,theta" CSV. Returns false and sets err on failure.
static bool readTrajectories(const QString& path, QVector<Trajectory>& out, QString& err) {
    out.clear();
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) {
        err = QString("%1 not found. Run automata.exe first.").arg(QFileInfo(path).fileName());
        return false;
    }
    QTextStream in(&f);
    QString header = in.readLine();
    QStringList cols = header.trimmed().split(',');
    int iId = cols.indexOf("traj_id"), iX = cols.indexOf("x1"), iY = cols.indexOf("x2");
    if (iId < 0 || iX < 0 || iY < 0) {
        err = QString("%1: unexpected header \"%2\"").arg(QFileInfo(path).fileName(), header);
        return false;
    }
    QMap<int, int> index;  // traj_id -> position in out, keeps file order
    int lineNo = 1;
    while (!in.atEnd()) {
        QString line = in.readLine().trimmed();
        ++lineNo;
        if (line.isEmpty()) continue;
        QStringList v = line.split(',');
        bool ok1 = false, ok2 = false, ok3 = false;
        int id = v.value(iId).toInt(&ok1);
        double x = v.value(iX).toDouble(&ok2), y = v.value(iY).toDouble(&ok3);
        if (!ok1 || !ok2 || !ok3) {
            err = QString("%1: bad value on line %2").arg(QFileInfo(path).fileName()).arg(lineNo);
            return false;
        }
        if (!index.contains(id)) {
            index[id] = out.size();
            out.push_back(Trajectory{id, {}});
        }
        out[index[id]].pts.push_back(QPointF(x, y));
    }
    return true;
}

// ------------------------------------------------------------ regions ----
// Same geometry and colours as plot.py: (x_lo, y_lo, width, height).
struct Region {
    const char* name;
    QRectF r;
    QColor fill, edge;
    bool labelled;
};
static const Region kRegions[] = {
    {"R4", QRectF(3.0, 3.0, 4.0, 4.0), QColor(0xf4, 0xa0, 0x80, 179), QColor("#c04000"), false},
    {"R1", QRectF(4.0, 8.5, 1.0, 1.0), QColor("#f5f0a0"), QColor("#8c8c00"), true},
    {"R2", QRectF(8.5, 2.0, 1.0, 1.0), QColor("#b8d8f0"), QColor("#2060a0"), true},
    {"R3", QRectF(2.0, 0.5, 1.0, 1.0), QColor("#b8e8b8"), QColor("#206020"), true},
};

// --------------------------------------------------------- plot widget ----

class PlotWidget : public QWidget {
public:
    enum Kind { Figure6, Figure7 };

    PlotWidget(Kind kind, QWidget* parent = nullptr) : QWidget(parent), kind_(kind) {
        setMinimumSize(420, 420);
        setMouseTracking(true);
        setAutoFillBackground(true);
        QPalette p = palette();
        p.setColor(QPalette::Window, Qt::white);
        setPalette(p);
    }

    std::function<void(const QString&)> onStatus;

    QString csvName() const {
        return kind_ == Figure6 ? "trajectories_fig6.csv" : "trajectories_fig7.csv";
    }
    QString pngName() const { return kind_ == Figure6 ? "figure6.png" : "figure7.png"; }

    // Clears the data and shows a message in the plot area instead.
    void setMessage(const QString& msg) {
        trajs_.clear();
        ok_ = false;
        error_ = msg;
        update();
    }

    bool load(const QString& dir, QString& err) {
        ok_ = readTrajectories(dir + "/" + csvName(), trajs_, err);
        error_ = ok_ ? QString() : err;
        update();
        return ok_;
    }

    // Render to an image of the given size (used by --save and "Save PNG").
    QImage renderImage(int w, int h) const {
        QImage img(w, h, QImage::Format_ARGB32_Premultiplied);
        img.fill(Qt::white);
        QPainter p(&img);
        draw(p, QRectF(0, 0, w, h), w / 560.0);
        return img;
    }

protected:
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        draw(p, QRectF(rect()), std::max(0.75, std::min(width(), height()) / 560.0));
    }

    void mouseMoveEvent(QMouseEvent* e) override {
        if (!onStatus) return;
        QPointF d = toData(e->position());
        if (plotRect_.contains(e->position()))
            onStatus(QString("x1 = %1   x2 = %2").arg(d.x(), 0, 'f', 2).arg(d.y(), 0, 'f', 2));
        else
            onStatus(QString());
    }

private:
    Kind kind_;
    QVector<Trajectory> trajs_;
    bool ok_ = false;
    QString error_ = "No data loaded.";
    mutable QRectF plotRect_;

    QPointF toScreen(QPointF d) const {
        return QPointF(plotRect_.left() + d.x() / 10.0 * plotRect_.width(),
                       plotRect_.bottom() - d.y() / 10.0 * plotRect_.height());
    }
    QPointF toData(QPointF s) const {
        return QPointF((s.x() - plotRect_.left()) / plotRect_.width() * 10.0,
                       (plotRect_.bottom() - s.y()) / plotRect_.height() * 10.0);
    }
    QRectF toScreen(const QRectF& d) const {
        QPointF a = toScreen(d.bottomLeft() - QPointF(0, d.height()));  // (x_lo, y_lo)
        QPointF b = toScreen(QPointF(d.right(), d.top() + d.height()));  // (x_hi, y_hi)
        return QRectF(QPointF(a.x(), b.y()), QPointF(b.x(), a.y()));
    }

    // Draws "x" with a subscript digit, centred at c, optionally rotated -90 degrees.
    static void drawSubscripted(QPainter& p, QPointF c, const QString& sub, double s, bool vertical) {
        QFont base = p.font();
        QFont f = base;
        f.setPointSizeF(11 * s);
        f.setItalic(true);
        QFont fs = f;
        fs.setPointSizeF(8 * s);
        fs.setItalic(false);
        QFontMetricsF m(f), ms(fs);
        double w = m.horizontalAdvance("x") + ms.horizontalAdvance(sub);
        p.save();
        p.translate(c);
        if (vertical) p.rotate(-90);
        p.setFont(f);
        p.drawText(QPointF(-w / 2, m.ascent() / 2 - 1), "x");
        p.setFont(fs);
        p.drawText(QPointF(-w / 2 + m.horizontalAdvance("x"), m.ascent() / 2 + 3 * s), sub);
        p.restore();
        p.setFont(base);
    }

    void draw(QPainter& p, QRectF area, double s) const {
        p.setRenderHint(QPainter::Antialiasing, true);
        p.setRenderHint(QPainter::TextAntialiasing, true);

        const QString title = kind_ == Figure6
            ? "Figure 6 – Closed-loop trajectories\nfor two initial conditions"
            : "Figure 7 – 50 noisy trajectories from (6.8, 9, 0)";

        QFont font = p.font();
        font.setPointSizeF(9 * s);
        p.setFont(font);
        QFontMetricsF fm(font);

        // Layout: square plot area, room for title, tick labels and axis labels.
        double top = 2.4 * fm.height() + 10 * s;
        double left = 3.2 * fm.height() + 10 * s;
        double bottom = 3.0 * fm.height() + 6 * s;
        double right = 14 * s;
        double side = std::min(area.width() - left - right, area.height() - top - bottom);
        side = std::max(side, 50.0);
        double x0 = area.left() + left + (area.width() - left - right - side) / 2;
        double y0 = area.top() + top + (area.height() - top - bottom - side) / 2;
        plotRect_ = QRectF(x0, y0, side, side);

        // Title
        QFont tf = font;
        tf.setPointSizeF(10 * s);
        p.setFont(tf);
        p.setPen(Qt::black);
        p.drawText(QRectF(area.left(), area.top() + 4 * s, area.width(), y0 - area.top() - 14 * s),
                   Qt::AlignHCenter | Qt::AlignBottom, title);
        p.setFont(font);

        // Grid (dashed, light) and ticks every 2 units
        QPen gridPen(QColor(0, 0, 0, 60), 0.6 * s, Qt::DashLine);
        for (int v = 0; v <= 10; v += 2) {
            QPointF a = toScreen(QPointF(v, 0)), b = toScreen(QPointF(v, 10));
            QPointF c = toScreen(QPointF(0, v)), d = toScreen(QPointF(10, v));
            p.setPen(gridPen);
            if (v != 0 && v != 10) {
                p.drawLine(a, b);
                p.drawLine(c, d);
            }
            p.setPen(QPen(Qt::black, 1.0 * s));
            p.drawLine(a, a + QPointF(0, 4 * s));
            p.drawLine(c, c - QPointF(4 * s, 0));
            QString t = QString::number(v);
            p.drawText(QRectF(a.x() - 20 * s, a.y() + 5 * s, 40 * s, fm.height()), Qt::AlignHCenter | Qt::AlignTop, t);
            p.drawText(QRectF(c.x() - 50 * s, c.y() - fm.height() / 2, 44 * s, fm.height()),
                       Qt::AlignRight | Qt::AlignVCenter, t);
        }

        // Regions
        p.setClipRect(plotRect_);
        QFont rf = font;
        rf.setPointSizeF(8 * s);
        rf.setBold(true);
        for (const Region& r : kRegions) {
            QRectF sr = toScreen(r.r);
            p.setPen(QPen(r.edge, 1.5 * s));
            p.setBrush(r.fill);
            p.drawRect(sr);
            if (r.labelled) {
                p.setFont(rf);
                p.setPen(Qt::black);
                p.drawText(sr, Qt::AlignCenter, r.name);
            }
        }
        p.setBrush(Qt::NoBrush);
        p.setFont(font);

        // Trajectories
        if (ok_) {
            if (kind_ == Figure6) drawFigure6(p, s);
            else drawFigure7(p, s);
        }
        p.setClipping(false);

        // Frame
        p.setPen(QPen(Qt::black, 1.0 * s));
        p.drawRect(plotRect_);

        // Axis labels
        drawSubscripted(p, QPointF(plotRect_.center().x(), plotRect_.bottom() + fm.height() + 16 * s), "1", s, false);
        drawSubscripted(p, QPointF(plotRect_.left() - 2.4 * fm.height() - 6 * s, plotRect_.center().y()), "2", s, true);

        if (!ok_) {
            p.setPen(QColor("#c04000"));
            p.drawText(plotRect_.adjusted(10, 10, -10, -10), Qt::AlignCenter | Qt::TextWordWrap, error_);
        }
    }

    void drawPolyline(QPainter& p, const Trajectory& t) const {
        QPainterPath path;
        for (int i = 0; i < t.pts.size(); ++i) {
            QPointF q = toScreen(t.pts[i]);
            if (i == 0) path.moveTo(q);
            else path.lineTo(q);
        }
        p.drawPath(path);
    }

    void drawFigure6(QPainter& p, double s) const {
        // Same colours and labels as plot.py
        const QMap<int, QColor> colors{{1, QColor("#2255cc")}, {2, QColor("#cc5500")}};
        const QMap<int, QString> labels{{1, "(0.5, 4.5, 0)"}, {2, "(0.5, 4.0, 0)"}};
        QVector<int> drawn;
        for (const Trajectory& t : trajs_) {
            if (!colors.contains(t.id) || t.pts.isEmpty()) continue;
            QColor c = colors[t.id];
            p.setPen(QPen(c, 1.4 * s, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            p.setBrush(Qt::NoBrush);
            drawPolyline(p, t);
            p.setPen(Qt::NoPen);
            p.setBrush(c);
            for (int i = 0; i < t.pts.size(); i += 2)  // step markers every 2 points
                p.drawEllipse(toScreen(t.pts[i]), 1.8 * s, 1.8 * s);
            QPointF st = toScreen(t.pts[0]);              // start marker
            p.drawRect(QRectF(st.x() - 4 * s, st.y() - 4 * s, 8 * s, 8 * s));
            drawn.push_back(t.id);
        }
        p.setBrush(Qt::NoBrush);

        // Legend, upper right
        if (drawn.isEmpty()) return;
        QFont lf = p.font();
        lf.setPointSizeF(8 * s);
        p.setFont(lf);
        QFontMetricsF m(lf);
        double rowH = m.height() + 4 * s;
        double w = 0;
        for (int id : drawn) w = std::max(w, m.horizontalAdvance(labels[id]));
        QRectF box(plotRect_.right() - w - 46 * s, plotRect_.top() + 8 * s,
                   w + 38 * s, rowH * drawn.size() + 6 * s);
        p.setPen(QPen(QColor(0, 0, 0, 70), 0.8 * s));
        p.setBrush(QColor(255, 255, 255, 220));
        p.drawRoundedRect(box, 3 * s, 3 * s);
        for (int k = 0; k < drawn.size(); ++k) {
            double y = box.top() + 3 * s + rowH * (k + 0.5);
            p.setPen(QPen(colors[drawn[k]], 1.4 * s));
            p.drawLine(QPointF(box.left() + 6 * s, y), QPointF(box.left() + 26 * s, y));
            p.setPen(Qt::black);
            p.drawText(QPointF(box.left() + 32 * s, y + m.ascent() / 2 - 1), labels[drawn[k]]);
        }
        p.setBrush(Qt::NoBrush);
    }

    void drawFigure7(QPainter& p, double s) const {
        QColor c("#cc1111");
        c.setAlphaF(0.5);
        p.setPen(QPen(c, 0.6 * s, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.setBrush(Qt::NoBrush);
        for (const Trajectory& t : trajs_) drawPolyline(p, t);
        // start point
        p.setPen(Qt::NoPen);
        p.setBrush(QColor("#cc1111"));
        p.drawEllipse(toScreen(QPointF(6.8, 9.0)), 3.5 * s, 3.5 * s);
        p.setBrush(Qt::NoBrush);
    }
};

// ---------------------------------------------------------------- main ----

static const char* kCsvFiles[] = {"trajectories_fig6.csv", "trajectories_fig7.csv"};

static void removeCsvFiles(const QString& dir) {
    for (const char* name : kCsvFiles) QFile::remove(dir + "/" + name);
}

// Environment for automata.exe. It is built with g++, and the folder that
// holds the Qt DLLs can also hold other versions of the g++ runtime DLLs
// (true for the miniforge Qt), which make automata.exe crash at startup. So
// drop every PATH entry that contains Qt6Core.dll.
static QProcessEnvironment simulationEnvironment() {
    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    QStringList kept;
    for (const QString& p : env.value("PATH").split(';', Qt::SkipEmptyParts))
        if (!QFileInfo::exists(QDir(p).filePath("Qt6Core.dll"))) kept << p;
    env.insert("PATH", kept.join(';'));
    return env;
}

// Last non-empty line of a block of process output.
static QString lastLine(const QByteArray& bytes) {
    QStringList lines = QString::fromLocal8Bit(bytes).split('\n', Qt::SkipEmptyParts);
    for (int i = lines.size() - 1; i >= 0; --i)
        if (!lines[i].trimmed().isEmpty()) return lines[i].trimmed();
    return QString();
}

int main(int argc, char** argv) {
#ifdef _WIN32
    // Built as a GUI program (no console window of its own). When started
    // from a terminal, print messages (e.g. for --save) to that terminal.
    // (Only if the output is not already redirected to a file or pipe.)
    HANDLE h = GetStdHandle(STD_OUTPUT_HANDLE);
    if ((h == nullptr || h == INVALID_HANDLE_VALUE) && AttachConsole(ATTACH_PARENT_PROCESS)) {
        freopen("CONOUT$", "w", stdout);
        freopen("CONOUT$", "w", stderr);
    }
#endif
    QApplication app(argc, argv);
    QStringList args = app.arguments();
    // The simulation runs in the folder that holds plot_viewer.exe and automata.exe.
    const QString dir = QCoreApplication::applicationDirPath();
    const QString simExe = dir + "/automata.exe";
    const bool saveOnly = args.contains("--save");
    const bool keepCsv = args.contains("--keep-csv");
    const int pngSize = 825;  // 5.5 in at 150 dpi, as in plot.py

    if (!QFileInfo::exists(simExe)) {
        QString msg = "automata.exe not found next to plot_viewer.exe. Build it first:\n"
                      "g++ -std=c++17 -O2 main.cpp automaton_controller.cpp controller.cpp -o automata.exe";
        if (saveOnly) {
            QTextStream(stderr) << msg << "\n";
            return 1;
        }
        QMessageBox::critical(nullptr, "Closed-loop trajectories", msg);
        return 1;
    }

    PlotWidget* fig6 = new PlotWidget(PlotWidget::Figure6);
    PlotWidget* fig7 = new PlotWidget(PlotWidget::Figure7);
    PlotWidget* figs[] = {fig6, fig7};

    // Reads the CSVs written by the simulation into memory, then deletes them.
    auto loadResults = [&](QStringList& errs) {
        for (PlotWidget* f : figs) {
            QString err;
            if (!f->load(dir, err)) errs << err;
        }
        if (!keepCsv) removeCsvFiles(dir);
    };

    if (saveOnly) {
        QTextStream out(stdout);
        out << "Running automata.exe (takes about a minute) ...\n";
        out.flush();
        removeCsvFiles(dir);  // never plot stale data
        QProcess proc;
        proc.setWorkingDirectory(dir);
        proc.setProcessEnvironment(simulationEnvironment());
        proc.setProcessChannelMode(QProcess::ForwardedChannels);
        proc.start(simExe, QStringList());
        if (!proc.waitForStarted() || !proc.waitForFinished(-1) ||
            proc.exitStatus() != QProcess::NormalExit || proc.exitCode() != 0) {
            QTextStream(stderr) << "automata.exe failed.\n";
            removeCsvFiles(dir);
            return 1;
        }
        QStringList errs;
        loadResults(errs);
        int rc = 0;
        for (const QString& e : errs) { QTextStream(stderr) << e << "\n"; rc = 1; }
        if (rc == 0) {
            for (PlotWidget* f : figs) {
                QString path = dir + "/" + f->pngName();
                if (f->renderImage(pngSize, pngSize).save(path)) out << "Saved " << path << "\n";
                else { QTextStream(stderr) << "Could not write " << path << "\n"; rc = 1; }
            }
        }
        delete fig6;
        delete fig7;
        return rc;
    }

    QMainWindow win;
    win.setWindowTitle("Closed-loop trajectories");
    QWidget* central = new QWidget;
    QVBoxLayout* layout = new QVBoxLayout(central);
    QTabWidget* tabs = new QTabWidget;
    tabs->addTab(fig6, "Figure 6");
    tabs->addTab(fig7, "Figure 7");
    layout->addWidget(tabs);

    QHBoxLayout* buttons = new QHBoxLayout;
    QProgressBar* busy = new QProgressBar;
    busy->setRange(0, 0);  // indeterminate
    busy->setMaximumWidth(160);
    busy->setTextVisible(false);
    QPushButton* rerun = new QPushButton("Run simulation again");
    QPushButton* save = new QPushButton("Save PNGs");
    buttons->addWidget(busy);
    buttons->addStretch();
    buttons->addWidget(rerun);
    buttons->addWidget(save);
    layout->addLayout(buttons);
    win.setCentralWidget(central);

    for (PlotWidget* f : figs)
        f->onStatus = [&win](const QString& msg) { win.statusBar()->showMessage(msg); };

    QProcess proc;
    proc.setWorkingDirectory(dir);
    proc.setProcessEnvironment(simulationEnvironment());
    QElapsedTimer clock;

    auto setRunning = [&](bool running) {
        busy->setVisible(running);
        rerun->setEnabled(!running);
        save->setEnabled(!running);
    };

    auto startSimulation = [&]() {
        removeCsvFiles(dir);  // never plot stale data
        for (PlotWidget* f : figs)
            f->setMessage("Running the simulation (automata.exe)...\nThis takes about a minute.");
        setRunning(true);
        win.statusBar()->showMessage("Running automata.exe ...");
        clock.start();
        proc.start(simExe, QStringList());
    };

    QObject::connect(&proc, &QProcess::readyReadStandardOutput, [&]() {
        QString line = lastLine(proc.readAllStandardOutput());
        if (!line.isEmpty()) win.statusBar()->showMessage("automata.exe: " + line);
    });
    QObject::connect(&proc, &QProcess::errorOccurred, [&](QProcess::ProcessError e) {
        if (e != QProcess::FailedToStart) return;
        setRunning(false);
        for (PlotWidget* f : figs) f->setMessage("Could not start automata.exe.");
        win.statusBar()->showMessage("Could not start automata.exe");
    });
    QObject::connect(&proc, &QProcess::finished, [&](int code, QProcess::ExitStatus status) {
        setRunning(false);
        double secs = clock.elapsed() / 1000.0;
        if (status != QProcess::NormalExit || code != 0) {
            removeCsvFiles(dir);
            QString err = lastLine(proc.readAllStandardError());
            for (PlotWidget* f : figs) f->setMessage("automata.exe failed.\n" + err);
            win.statusBar()->showMessage("automata.exe failed (exit code " + QString::number(code) + ")");
            return;
        }
        QStringList errs;
        loadResults(errs);
        win.statusBar()->showMessage(errs.isEmpty()
            ? QString("Simulation finished in %1 s.").arg(secs, 0, 'f', 1)
            : errs.join("  "));
    });

    QObject::connect(rerun, &QPushButton::clicked, startSimulation);
    QObject::connect(save, &QPushButton::clicked, [&]() {
        QStringList saved;
        for (PlotWidget* f : figs) {
            QString out = dir + "/" + f->pngName();
            if (f->renderImage(pngSize, pngSize).save(out)) saved << f->pngName();
        }
        win.statusBar()->showMessage("Saved " + saved.join(", "), 5000);
    });

    win.resize(640, 740);
    win.show();
    startSimulation();
    int rc = app.exec();
    if (proc.state() != QProcess::NotRunning) {  // window closed mid-run
        proc.kill();
        proc.waitForFinished(3000);
        removeCsvFiles(dir);
    }
    return rc;
}
