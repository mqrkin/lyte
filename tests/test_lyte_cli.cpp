#include <QFile>
#include <QImage>
#include <QProcess>
#include <QProcessEnvironment>
#include <QTemporaryDir>
#include <QtTest/QtTest>

namespace {

struct CliResult {
    QProcess::ExitStatus exitStatus = QProcess::CrashExit;
    int exitCode = -1;
    QString stdoutText;
    QString stderrText;
};

CliResult runLyte(const QStringList &args, const QString &homeDir, const QString &configDir) {
    QProcess proc;
    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    env.insert(QStringLiteral("HOME"), homeDir);
    env.insert(QStringLiteral("XDG_CONFIG_HOME"), configDir);
    env.insert(QStringLiteral("QT_QPA_PLATFORM"), QStringLiteral("offscreen"));
    env.insert(QStringLiteral("WAYLAND_DISPLAY"), QString());
    env.insert(QStringLiteral("DISPLAY"), QString());
    proc.setProcessEnvironment(env);

    proc.start(QStringLiteral(LYTE_BINARY_PATH), args);
    if (!proc.waitForStarted(5000)) {
        return {QProcess::CrashExit, -1, {}, QStringLiteral("Failed to start lyte")};
    }
    if (!proc.waitForFinished(15000)) {
        proc.kill();
        proc.waitForFinished(3000);
        return {QProcess::CrashExit, -1, {}, QStringLiteral("Timed out waiting for lyte")};
    }

    return {
        proc.exitStatus(),
        proc.exitCode(),
        QString::fromUtf8(proc.readAllStandardOutput()),
        QString::fromUtf8(proc.readAllStandardError())
    };
}

} // namespace

class TestLyteCli : public QObject {
    Q_OBJECT

private slots:
    void cli_version_help_and_invalid_flag_errors() {
        QTemporaryDir sandbox;
        QVERIFY(sandbox.isValid());
        const QString homeDir = sandbox.filePath(QStringLiteral("home"));
        const QString cfgDir = sandbox.filePath(QStringLiteral("cfg"));

        const CliResult ver = runLyte({QStringLiteral("--version")}, homeDir, cfgDir);
        QCOMPARE(ver.exitStatus, QProcess::NormalExit);
        QCOMPARE(ver.exitCode, 0);
        QVERIFY(ver.stdoutText.contains(QStringLiteral("lyte 0.1.0")));

        const CliResult help = runLyte({QStringLiteral("--help")}, homeDir, cfgDir);
        QCOMPARE(help.exitStatus, QProcess::NormalExit);
        QCOMPARE(help.exitCode, 0);
        QVERIFY(help.stdoutText.contains(QStringLiteral("--dark")));
        QVERIFY(help.stdoutText.contains(QStringLiteral("--light")));
        QVERIFY(help.stdoutText.contains(QStringLiteral("--screenshot-edit")));
        QVERIFY(help.stdoutText.contains(QStringLiteral("--screenshot-preview")));

        const CliResult conflict = runLyte({QStringLiteral("--dark"), QStringLiteral("--light")}, homeDir, cfgDir);
        QCOMPARE(conflict.exitStatus, QProcess::NormalExit);
        QCOMPARE(conflict.exitCode, 2);
        QVERIFY(!conflict.stderrText.isEmpty());

        const CliResult unknown = runLyte({QStringLiteral("--unknown-flag-xyz")}, homeDir, cfgDir);
        QCOMPARE(unknown.exitStatus, QProcess::NormalExit);
        QVERIFY(unknown.exitCode != 0);
        QVERIFY(!unknown.stderrText.isEmpty());
    }

    void cli_offscreen_screenshots_write_valid_pngs_and_fail_on_unwritable_path() {
        QTemporaryDir sandbox;
        QVERIFY(sandbox.isValid());
        const QString homeDir = sandbox.filePath(QStringLiteral("home"));
        const QString cfgDir = sandbox.filePath(QStringLiteral("cfg"));
        const QString mdPath = sandbox.filePath(QStringLiteral("sample.md"));
        const QString editPng = sandbox.filePath(QStringLiteral("edit.png"));
        const QString previewPng = sandbox.filePath(QStringLiteral("preview.png"));

        QFile md(mdPath);
        QVERIFY(md.open(QIODevice::WriteOnly | QIODevice::Text));
        md.write("# CLI Screenshot Test\n\n- [x] Works offscreen\n");
        md.close();

        const CliResult ok = runLyte({
            QStringLiteral("--dark"),
            QStringLiteral("--screenshot-edit"), editPng,
            QStringLiteral("--screenshot-preview"), previewPng,
            mdPath
        }, homeDir, cfgDir);
        QCOMPARE(ok.exitStatus, QProcess::NormalExit);
        QCOMPARE(ok.exitCode, 0);

        const QImage editImg(editPng);
        QVERIFY(!editImg.isNull());
        QVERIFY(editImg.width() >= 480);
        QVERIFY(editImg.height() >= 320);

        const QImage previewImg(previewPng);
        QVERIFY(!previewImg.isNull());
        QVERIFY(previewImg.width() >= 480);
        QVERIFY(previewImg.height() >= 320);

        const CliResult bad = runLyte({
            QStringLiteral("--screenshot-edit"), QStringLiteral("/nonexistent_dir_xyz/out.png"),
            mdPath
        }, homeDir, cfgDir);
        QCOMPARE(bad.exitStatus, QProcess::NormalExit);
        QVERIFY(bad.exitCode != 0);
        QVERIFY(!bad.stderrText.isEmpty());
    }
};

QTEST_MAIN(TestLyteCli)
#include "test_lyte_cli.moc"
