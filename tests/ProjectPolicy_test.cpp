// SPDX-License-Identifier: GPL-3.0-only

#include <QCryptographicHash>
#include <QFile>
#include <QTemporaryDir>
#include <QTest>

#include "project/ProjectPolicy.h"

class ProjectPolicyTest : public QObject {
    Q_OBJECT

   private slots:
    void validatesThePinnedVersion()
    {
        const auto policy = ProjectPolicy::fromJson(R"json({
            "enabled": true,
            "minecraftVersion": "1.21.1",
            "modLoader": "forge",
            "forgeVersion": "51.0.33",
            "mods": []
        })json");

        QVERIFY(policy.valid());
        QVERIFY(policy.validateVersion("1.21.1", { "forge" }, "51.0.33").isEmpty());
        QVERIFY(!policy.validateVersion("1.20.1", { "forge" }, "51.0.33").isEmpty());
        QVERIFY(!policy.validateVersion("1.21.1", { "fabric" }, "51.0.33").isEmpty());
        QVERIFY(!policy.validateVersion("1.21.1", { "forge" }, "51.0.34").isEmpty());
    }

    void validatesModHashAndDisabledFiles()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());

        const QByteArray contents = "approved detective mod";
        const auto hash = QCryptographicHash::hash(contents, QCryptographicHash::Sha256).toHex();
        const auto json = QString(R"json({
            "enabled": true,
            "minecraftVersion": "1.21.1",
            "modLoader": "forge",
            "mods": [{
                "id": "detective-mod",
                "fileName": "detective-mod.jar",
                "sha256": "%1"
            }]
        })json")
                              .arg(QString::fromLatin1(hash));
        const auto policy = ProjectPolicy::fromJson(json.toUtf8());

        const auto modPath = directory.filePath("detective-mod.jar");
        QFile mod(modPath);
        QVERIFY(mod.open(QIODevice::WriteOnly));
        QCOMPARE(mod.write(contents), contents.size());
        mod.close();

        QString reason;
        QVERIFY(policy.validateModFile(QFileInfo(modPath), &reason));

        const auto disabledPath = directory.filePath("detective-mod.jar.disabled");
        QVERIFY(QFile::rename(modPath, disabledPath));
        QVERIFY(policy.validateModFile(QFileInfo(disabledPath), &reason));

        const auto unknownPath = directory.filePath("unknown.jar");
        QFile unknown(unknownPath);
        QVERIFY(unknown.open(QIODevice::WriteOnly));
        QVERIFY(unknown.write("not in the catalog") > 0);
        unknown.close();
        QVERIFY(!policy.validateModFile(QFileInfo(unknownPath), &reason));
    }

    void rejectsIncompleteCatalogEntries()
    {
        QString error;
        const auto policy = ProjectPolicy::fromJson(R"json({
            "enabled": true,
            "minecraftVersion": "1.21.1",
            "modLoader": "forge",
            "mods": [{"fileName": "missing-hash.jar"}]
        })json",
                                                    &error);

        QVERIFY(!policy.valid());
        QVERIFY(!error.isEmpty());
        QVERIFY(!policy.validateVersion("1.21.1", { "forge" }, "51.0.33").isEmpty());
    }
};

QTEST_GUILESS_MAIN(ProjectPolicyTest)

#include "ProjectPolicy_test.moc"
