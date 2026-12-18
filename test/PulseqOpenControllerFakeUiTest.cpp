#include <QtTest/QtTest>

#include "IPulseqLoadUi.h"
#include "mainwindow.h"
#include "PulseqLoader.h"
#include "PulseqOpenController.h"

#include <QTemporaryDir>
#include <QFile>
#include <QApplication>
#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>

class FakePulseqLoadUi : public IPulseqLoadUi
{
public:
    struct Message
    {
        QString title;
        QString text;
    };

    QWidget* dialogParent() const override { return nullptr; }
    void setBusy(bool busy) override { busyStates.append(busy); }
    void clearLoadedState() override
    {
        ++clearLoadedStateCount;
        hideProgress();
    }
    void clearWindowFilePath() override { ++clearWindowFilePathCount; }
    void hideVersionLabel() override { ++hideVersionLabelCount; }
    void showProgress() override { ++showProgressCount; }
    void setProgressValue(int value) override { progressValues.append(value); }
    void hideProgress() override { ++hideProgressCount; }
    void showWarning(const QString& title, const QString& message) override { warnings.append({title, message}); }
    void showCritical(const QString& title, const QString& message) override { criticals.append({title, message}); }
    void setLoadedTitle(const QString& path) override { loadedTitles.append(path); }
    void refreshTrajectoryPlot() override { ++refreshTrajectoryPlotCount; }

    QVector<bool> busyStates;
    QVector<int> progressValues;
    QVector<Message> warnings;
    QVector<Message> criticals;
    QStringList loadedTitles;
    int clearLoadedStateCount {0};
    int clearWindowFilePathCount {0};
    int hideVersionLabelCount {0};
    int showProgressCount {0};
    int hideProgressCount {0};
    int refreshTrajectoryPlotCount {0};
};

class PulseqOpenControllerFakeUiTest : public QObject
{
    Q_OBJECT

private:
    static QString writeInvalidSeq(QTemporaryDir& dir, const QString& name)
    {
        const QString invalidPath = dir.filePath(name);
        QFile invalidFile(invalidPath);
        if (!invalidFile.open(QIODevice::WriteOnly | QIODevice::Text))
            return QString();
        invalidFile.write("[DEFINITIONS]\nName invalid\n");
        invalidFile.close();
        return invalidPath;
    }

    static QString resolveSeq(const QString& name)
    {
#ifdef SEQ_FILES_DIR
        {
            const QString path = QStringLiteral(SEQ_FILES_DIR) + "/" + name;
            if (QFile::exists(path))
                return QFileInfo(path).absoluteFilePath();
        }
#endif
        QString path = QCoreApplication::applicationDirPath() + "/../test/seq_files/" + name;
        if (!QFile::exists(path)) {
            path = QDir(QCoreApplication::applicationDirPath() + "/../../")
                       .absoluteFilePath("test/seq_files/" + name);
        }
        return QFileInfo(path).absoluteFilePath();
    }

private slots:
    void emptyPath_isNoOpWithoutUi()
    {
        PulseqLoader loader(nullptr);
        FakePulseqLoadUi ui;
        PulseqOpenController controller(loader, ui);

        const OpenResult result = controller.openPath(QStringLiteral("  "));

        QVERIFY(!result.ok);
        QVERIFY(result.isNoOp());
        QVERIFY(result.errorTitle.isEmpty());
        QVERIFY(ui.warnings.isEmpty());
        QVERIFY(ui.criticals.isEmpty());
        QVERIFY(ui.busyStates.isEmpty());
    }

    void missingPath_returnsStructuredWarning()
    {
        PulseqLoader loader(nullptr);
        FakePulseqLoadUi ui;
        PulseqOpenController controller(loader, ui);

        const QString missingPath = QDir::temp().absoluteFilePath(QStringLiteral("seqeyes_missing_file.seq"));
        QFile::remove(missingPath);

        const OpenResult result = controller.openPath(missingPath);

        QVERIFY(!result.ok);
        QCOMPARE(result.status, OpenResult::Status::Warning);
        QCOMPARE(result.errorTitle, QStringLiteral("File Error"));
        QVERIFY(result.errorMessage.contains(QStringLiteral("File does not exist")));
        QCOMPARE(ui.warnings.size(), 1);
        QCOMPARE(ui.warnings[0].title, QStringLiteral("File Error"));
        QVERIFY(ui.warnings[0].text.contains(missingPath));
        QVERIFY(ui.criticals.isEmpty());
        QVERIFY(ui.busyStates.isEmpty());
    }

    void nonSeqFile_returnsStructuredWarning()
    {
        PulseqLoader loader(nullptr);
        FakePulseqLoadUi ui;
        PulseqOpenController controller(loader, ui);

        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString textPath = dir.filePath(QStringLiteral("not_a_sequence.txt"));
        QFile file(textPath);
        QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Text));
        file.write("not a sequence\n");
        file.close();

        const OpenResult result = controller.openPath(textPath);

        QVERIFY(!result.ok);
        QCOMPARE(result.status, OpenResult::Status::Warning);
        QCOMPARE(result.errorTitle, QStringLiteral("File Error"));
        QVERIFY(result.errorMessage.contains(QStringLiteral("Please select a .seq, .bseq, .seqbin or .bin file")));
        QCOMPARE(ui.warnings.size(), 1);
        QCOMPARE(ui.warnings[0].title, QStringLiteral("File Error"));
        QVERIFY(ui.criticals.isEmpty());
        QVERIFY(ui.busyStates.isEmpty());
    }

    void successPath_drivesBusyProgressAndTitleInOrder()
    {
        MainWindow window;
        PulseqLoader* loader = window.getPulseqLoader();
        loader->setAutoStartTrajectoryAfterLoad(false);
        loader->setAutoStartPnsAfterLoad(false);

        auto fakeUi = std::make_unique<FakePulseqLoadUi>();
        FakePulseqLoadUi* ui = fakeUi.get();
        loader->setLoadUiForTesting(std::move(fakeUi));
        PulseqOpenController controller(*loader, *ui);

        const QString path = resolveSeq(QStringLiteral("writeFid.seq"));
        QVERIFY2(QFile::exists(path), qPrintable(path));

        const OpenResult result = controller.openPath(path);

        QVERIFY(result.ok);
        QCOMPARE(result.status, OpenResult::Status::Success);
        QCOMPARE(result.loadedPath, path);
        QCOMPARE(ui->busyStates, QVector<bool>({true, false}));
        QCOMPARE(ui->showProgressCount, 1);
        QVERIFY(!ui->progressValues.isEmpty());
        QCOMPARE(ui->progressValues.first(), 0);
        QCOMPARE(ui->progressValues.last(), 100);
        QVERIFY(ui->hideProgressCount >= 1);
        QCOMPARE(ui->loadedTitles.size(), 1);
        QCOMPARE(ui->loadedTitles[0], path);
        QVERIFY(ui->warnings.isEmpty());
        QVERIFY(ui->criticals.isEmpty());
        QCOMPARE(loader->getSequenceLoadState(), PulseqLoader::SequenceLoadState::Loaded);
    }

    void unrelatedBin_isRejectedBeforeLoading()
    {
        PulseqLoader loader(nullptr);
        FakePulseqLoadUi ui;
        PulseqOpenController controller(loader, ui);
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        // Even a valid text sequence must not pass the binary header check.
        const QString path = dir.filePath(QStringLiteral("text.BIN"));
        QVERIFY(QFile::copy(resolveSeq(QStringLiteral("writeFid.seq")), path));
        const auto result = controller.openPath(path);
        QCOMPARE(result.status, OpenResult::Status::Warning);
        QVERIFY(result.errorMessage.contains(QStringLiteral("Pulseq binary header")));
        QCOMPARE(ui.warnings.size(), 1);
        QVERIFY(ui.busyStates.isEmpty());
    }

    void binarySequence_preservesEventsAndCustomLabelsOnReopen_data()
    {
        QTest::addColumn<QString>("suffix");
        QTest::newRow("bseq") << QStringLiteral("bseq");
        QTest::newRow("seqbin") << QStringLiteral("seqbin");
        QTest::newRow("bin") << QStringLiteral("bin");
        QTest::newRow("mixed-case") << QStringLiteral("BiN");
    }

    void binarySequence_preservesEventsAndCustomLabelsOnReopen()
    {
        MainWindow window;
        auto* loader = window.getPulseqLoader();
        loader->setAutoStartTrajectoryAfterLoad(false);
        loader->setAutoStartPnsAfterLoad(false);
        auto fakeUi = std::make_unique<FakePulseqLoadUi>();
        auto* ui = fakeUi.get();
        loader->setLoadUiForTesting(std::move(fakeUi));
        PulseqOpenController controller(*loader, *ui);

        // Signed fixture from Pulseq MATLAB 1.5.2 writeBinary.
        QFETCH(QString, suffix);
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(QStringLiteral("rf_trid_adc.") + suffix);
        QVERIFY(QFile::copy(resolveSeq(QStringLiteral("rf_trid_adc.bseq")), path));
        for (int i = 0; i < 2; ++i) {
            QVERIFY(controller.openPath(path).ok);
            QVERIFY(loader->getSequence()->isBinary());
            const auto& blocks = loader->getDecodedSeqBlocks();
            QCOMPARE(blocks.size(), size_t(2));
            QVERIFY(blocks[0]->isRF());
            QVERIFY(blocks[1]->isTrapGradient(0));
            QVERIFY(blocks[1]->isADC());
            QCOMPARE(blocks[1]->GetADCEvent().numSamples, 16);
            QCOMPARE(blocks[1]->GetADCEvent().dwellTime, 62500);
            int value = 0;
            bool isFlag = false;
            QVERIFY(loader->getExtensionValueAfterBlock(0, QStringLiteral("TRID"), value, isFlag));
            QCOMPARE(value, 7);
            QVERIFY(!isFlag);
            QVERIFY(controller.openPath(resolveSeq(QStringLiteral("writeFid.seq"))).ok);
            QVERIFY(!loader->getSequence()->isBinary());
        }
    }

    void truncatedBinary_isRejected()
    {
        QFile fixture(resolveSeq(QStringLiteral("rf_trid_adc.bseq")));
        QVERIFY(fixture.open(QIODevice::ReadOnly));
        const QByteArray bytes = fixture.readAll();
        QTemporaryDir dir;
        QFile file(dir.filePath(QStringLiteral("broken.bseq")));
        for (const auto size : {qsizetype(12), bytes.size() - 1}) {
            QVERIFY(file.open(QIODevice::WriteOnly));
            QCOMPARE(file.write(bytes.left(size)), size);
            file.close();
            ExternalSequence sequence;
            QVERIFY(!sequence.load(file.fileName().toStdString()));
        }
    }

    void failurePath_restoresBusyHidesProgressAndShowsCritical()
    {
        MainWindow window;
        PulseqLoader* loader = window.getPulseqLoader();
        loader->setAutoStartTrajectoryAfterLoad(false);
        loader->setAutoStartPnsAfterLoad(false);

        auto fakeUi = std::make_unique<FakePulseqLoadUi>();
        FakePulseqLoadUi* ui = fakeUi.get();
        loader->setLoadUiForTesting(std::move(fakeUi));
        PulseqOpenController controller(*loader, *ui);

        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = writeInvalidSeq(dir, QStringLiteral("invalid.seq"));
        QVERIFY2(!path.isEmpty(), "Could not create invalid sequence file");

        const OpenResult result = controller.openPath(path);

        QVERIFY(!result.ok);
        QCOMPARE(result.status, OpenResult::Status::Error);
        QCOMPARE(result.errorTitle, QStringLiteral("Load Error"));
        QVERIFY(result.errorMessage.contains(QStringLiteral("Failed to read version information")));
        QCOMPARE(ui->busyStates, QVector<bool>({true, false}));
        QVERIFY(ui->hideProgressCount >= 1);
        QVERIFY(ui->loadedTitles.isEmpty());
        QCOMPARE(ui->warnings.size(), 0);
        QCOMPARE(ui->criticals.size(), 1);
        QCOMPARE(ui->criticals[0].title, QStringLiteral("Load Error"));
        QVERIFY(ui->criticals[0].text.contains(QStringLiteral("Failed to read version information")));
        QCOMPARE(loader->getSequenceLoadState(), PulseqLoader::SequenceLoadState::Blank);
    }

    void criticalError_usesUiAdapter()
    {
        MainWindow window;
        PulseqLoader* loader = window.getPulseqLoader();
        loader->setAutoStartTrajectoryAfterLoad(false);
        loader->setAutoStartPnsAfterLoad(false);

        auto fakeUi = std::make_unique<FakePulseqLoadUi>();
        FakePulseqLoadUi* ui = fakeUi.get();
        loader->setLoadUiForTesting(std::move(fakeUi));
        PulseqOpenController controller(*loader, *ui);

        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = writeInvalidSeq(dir, QStringLiteral("invalid.seq"));
        QVERIFY2(!path.isEmpty(), "Could not create invalid sequence file");

        const OpenResult result = controller.openPath(path);

        QVERIFY(!result.ok);
        QCOMPARE(result.errorTitle, QStringLiteral("Load Error"));
        QVERIFY(result.errorMessage.contains(QStringLiteral("Failed to read version information")));
        QCOMPARE(ui->criticals.size(), 1);
        QCOMPARE(ui->criticals[0].title, QStringLiteral("Load Error"));
        QVERIFY(ui->criticals[0].text.contains(QStringLiteral("Failed to read version information")));
    }
};

int main(int argc, char** argv)
{
    QApplication app(argc, argv);
    app.setOrganizationName(QStringLiteral("SeqEyesTest"));
    app.setApplicationName(QStringLiteral("PulseqOpenControllerFakeUiTest"));
    PulseqOpenControllerFakeUiTest tc;
    return QTest::qExec(&tc, argc, argv);
}

#include "PulseqOpenControllerFakeUiTest.moc"
