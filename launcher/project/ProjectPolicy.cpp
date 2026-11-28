// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Prism Launcher - Minecraft Launcher
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, version 3.
 */

#include "ProjectPolicy.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QDebug>
#include <QRegularExpression>
#include <QSet>
#include <utility>

namespace {

QString normalizedFileName(const QFileInfo& file)
{
    auto result = file.fileName();
    if (result.endsWith(".disabled", Qt::CaseInsensitive)) {
        result.chop(QStringLiteral(".disabled").size());
    }
    return result;
}

QString normalizedLoader(QString loader)
{
    return loader.trimmed().toLower();
}

QString calculateSha256(const QFileInfo& file)
{
    QFile input(file.absoluteFilePath());
    if (!input.open(QIODevice::ReadOnly)) {
        return {};
    }

    QCryptographicHash hash(QCryptographicHash::Sha256);
    if (!hash.addData(&input)) {
        return {};
    }
    return QString::fromLatin1(hash.result().toHex());
}

}  // namespace

const ProjectPolicy& ProjectPolicy::current()
{
    static const ProjectPolicy policy = loadEmbedded();
    return policy;
}

ProjectPolicy ProjectPolicy::loadEmbedded()
{
    QFile policyFile(QStringLiteral(":/project-policy.json"));
    if (!policyFile.open(QIODevice::ReadOnly)) {
        // A missing resource means that this is a regular Prism Launcher
        // build, not a project distribution. Keep upstream behavior intact.
        qWarning() << "Project policy resource is not available; project mode is disabled.";
        return {};
    }

    QString error;
    auto policy = fromJson(policyFile.readAll(), &error);
    if (!error.isEmpty()) {
        qCritical() << "Project policy is invalid:" << error;
    }
    return policy;
}

void ProjectPolicy::setError(QString* error, const QString& message)
{
    if (error != nullptr) {
        *error = message;
    }
}

ProjectPolicy ProjectPolicy::fromJson(const QByteArray& json, QString* error)
{
    ProjectPolicy policy;
    QJsonParseError parseError;
    const auto document = QJsonDocument::fromJson(json, &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
        policy.m_enabled = true;
        policy.m_valid = false;
        policy.m_error = parseError.errorString().isEmpty() ? QStringLiteral("the document must be a JSON object")
                                                            : parseError.errorString();
        setError(error, policy.m_error);
        return policy;
    }

    const auto object = document.object();
    policy.m_enabled = object.value(QStringLiteral("enabled")).toBool(false);
    policy.m_minecraftVersion = object.value(QStringLiteral("minecraftVersion")).toString().trimmed();
    policy.m_modLoader = normalizedLoader(object.value(QStringLiteral("modLoader")).toString());
    policy.m_forgeVersion = object.value(QStringLiteral("forgeVersion")).toString().trimmed();

    QString validationError;
    if (policy.m_minecraftVersion.isEmpty()) {
        validationError = QStringLiteral("minecraftVersion must not be empty");
    } else if (policy.m_modLoader != QStringLiteral("forge")) {
        validationError = QStringLiteral("only Forge is supported by the project policy");
    }

    const auto modsValue = object.value(QStringLiteral("mods"));
    if (validationError.isEmpty() && !modsValue.isUndefined() && !modsValue.isArray()) {
        validationError = QStringLiteral("mods must be an array");
    }

    if (validationError.isEmpty()) {
        const auto mods = modsValue.toArray();
        QSet<QString> fileNames;
        QSet<QString> hashes;
        for (qsizetype index = 0; index < mods.size(); ++index) {
            if (!mods.at(index).isObject()) {
                validationError = QStringLiteral("mods[%1] must be an object").arg(index);
                break;
            }

            const auto modObject = mods.at(index).toObject();
            AllowedMod mod;
            mod.id = modObject.value(QStringLiteral("id")).toString().trimmed();
            mod.fileName = modObject.value(QStringLiteral("fileName")).toString().trimmed();
            mod.sha256 = modObject.value(QStringLiteral("sha256")).toString().trimmed().toLower();

            if (mod.fileName.isEmpty()) {
                validationError = QStringLiteral("mods[%1].fileName must not be empty").arg(index);
                break;
            }
            if (!QRegularExpression(QStringLiteral("^[0-9a-f]{64}$")).match(mod.sha256).hasMatch()) {
                validationError = QStringLiteral("mods[%1].sha256 must be a 64-character hexadecimal SHA-256 hash").arg(index);
                break;
            }

            const auto fileKey = mod.fileName.toLower();
            if (fileNames.contains(fileKey)) {
                validationError = QStringLiteral("duplicate mod filename: %1").arg(mod.fileName);
                break;
            }
            if (hashes.contains(mod.sha256)) {
                validationError = QStringLiteral("duplicate mod SHA-256: %1").arg(mod.sha256);
                break;
            }

            fileNames.insert(fileKey);
            hashes.insert(mod.sha256);
            policy.m_allowedMods.append(std::move(mod));
        }
    }

    if (!validationError.isEmpty()) {
        policy.m_enabled = true;
        policy.m_valid = false;
        policy.m_error = validationError;
        setError(error, validationError);
    }

    return policy;
}

QStringList ProjectPolicy::validateVersion(const QString& actualMinecraftVersion,
                                           const QStringList& actualLoaders,
                                           const QString& actualForgeVersion) const
{
    if (!m_enabled) {
        return {};
    }
    if (!m_valid) {
        return { QStringLiteral("project-policy.json is invalid: %1").arg(m_error) };
    }

    QStringList errors;
    if (actualMinecraftVersion != m_minecraftVersion) {
        errors.append(QStringLiteral("Minecraft %1 is not allowed; required version is %2")
                          .arg(actualMinecraftVersion.isEmpty() ? QStringLiteral("(missing)") : actualMinecraftVersion,
                               m_minecraftVersion));
    }

    QStringList loaders;
    for (const auto& loader : actualLoaders) {
        const auto normalized = normalizedLoader(loader);
        if (!normalized.isEmpty() && !loaders.contains(normalized)) {
            loaders.append(normalized);
        }
    }

    if (loaders.size() != 1 || loaders.first() != m_modLoader) {
        errors.append(QStringLiteral("only the %1 mod loader is allowed (resolved: %2)")
                          .arg(m_modLoader, loaders.isEmpty() ? QStringLiteral("none") : loaders.join(", ")));
    }

    if (!m_forgeVersion.isEmpty() && actualForgeVersion != m_forgeVersion) {
        errors.append(QStringLiteral("Forge %1 is not allowed; required version is %2")
                          .arg(actualForgeVersion.isEmpty() ? QStringLiteral("(missing)") : actualForgeVersion, m_forgeVersion));
    }

    return errors;
}

bool ProjectPolicy::validateModFile(const QFileInfo& file, QString* reason) const
{
    if (!m_enabled) {
        return true;
    }
    if (!m_valid) {
        if (reason != nullptr) {
            *reason = QStringLiteral("project-policy.json is invalid: %1").arg(m_error);
        }
        return false;
    }
    if (!file.exists() || !file.isFile()) {
        if (reason != nullptr) {
            *reason = QStringLiteral("file does not exist or is not a regular file");
        }
        return false;
    }
    if (file.isSymLink()) {
        if (reason != nullptr) {
            *reason = QStringLiteral("symbolic links are not allowed");
        }
        return false;
    }

    const auto fileName = normalizedFileName(file).toLower();
    const auto actualHash = calculateSha256(file);
    if (actualHash.isEmpty()) {
        if (reason != nullptr) {
            *reason = QStringLiteral("could not calculate SHA-256");
        }
        return false;
    }

    for (const auto& allowed : m_allowedMods) {
        if (allowed.fileName.toLower() == fileName && allowed.sha256 == actualHash) {
            return true;
        }
    }

    if (reason != nullptr) {
        *reason = QStringLiteral("the file is not present in the project's mod catalog or its SHA-256 does not match");
    }
    return false;
}

QStringList ProjectPolicy::validateModDirectories(const QStringList& directories) const
{
    if (!m_enabled) {
        return {};
    }

    QStringList errors;
    for (const auto& path : directories) {
        if (path.isEmpty()) {
            continue;
        }

        const QDir directory(path);
        if (!directory.exists()) {
            continue;
        }

        const auto files = directory.entryInfoList(QDir::Files | QDir::Hidden | QDir::System | QDir::NoDotAndDotDot, QDir::Name);
        for (const auto& file : files) {
            QString reason;
            if (!validateModFile(file, &reason)) {
                errors.append(QStringLiteral("%1: %2").arg(file.fileName(), reason));
            }
        }
    }
    return errors;
}
