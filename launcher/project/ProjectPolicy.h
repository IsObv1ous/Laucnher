// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Prism Launcher - Minecraft Launcher
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, version 3.
 */

#pragma once

#include <QByteArray>
#include <QFileInfo>
#include <QList>
#include <QString>
#include <QStringList>

/**
 * Policy used by a project-specific launcher distribution.
 *
 * The policy is embedded in the launcher as project-policy.json. It is
 * intentionally separate from user settings: changing a launcher setting
 * must not be enough to disable the project's version and mod allow-list.
 */
class ProjectPolicy {
   public:
    struct AllowedMod {
        QString id;
        QString fileName;
        QString sha256;
    };

    /** Returns the policy embedded in this build. */
    static const ProjectPolicy& current();

    /** Parses a policy document. Exposed so the format can be unit-tested. */
    static ProjectPolicy fromJson(const QByteArray& json, QString* error = nullptr);

    bool enabled() const { return m_enabled; }
    bool valid() const { return m_valid; }

    QString minecraftVersion() const { return m_minecraftVersion; }
    QString modLoader() const { return m_modLoader; }
    QString forgeVersion() const { return m_forgeVersion; }
    QList<AllowedMod> allowedMods() const { return m_allowedMods; }

    /**
     * Checks the resolved components of an instance before it is launched.
     * An empty result means the version and loader satisfy the policy.
     */
    QStringList validateVersion(const QString& actualMinecraftVersion,
                                const QStringList& actualLoaders,
                                const QString& actualForgeVersion) const;

    /**
     * Checks one file against the catalog. SHA-256 is calculated from the
     * file itself, so a renamed or replaced jar cannot pass by filename alone.
     */
    bool validateModFile(const QFileInfo& file, QString* reason = nullptr) const;

    /** Checks all regular files directly inside the supplied mod directories. */
    QStringList validateModDirectories(const QStringList& directories) const;

   private:
    static ProjectPolicy loadEmbedded();
    static void setError(QString* error, const QString& message);

    bool m_enabled = false;
    bool m_valid = true;
    QString m_error;
    QString m_minecraftVersion;
    QString m_modLoader;
    QString m_forgeVersion;
    QList<AllowedMod> m_allowedMods;
};
