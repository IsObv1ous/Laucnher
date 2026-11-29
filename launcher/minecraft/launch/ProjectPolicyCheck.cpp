// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Prism Launcher - Minecraft Launcher
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, version 3.
 */

#include "ProjectPolicyCheck.h"

#include "launch/LaunchTask.h"
#include "minecraft/MinecraftInstance.h"
#include "minecraft/PackProfile.h"
#include "modplatform/ModIndex.h"
#include "project/ProjectPolicy.h"

void ProjectPolicyCheck::executeTask()
{
    const auto& policy = ProjectPolicy::current();
    if (!policy.enabled()) {
        emitSucceeded();
        return;
    }

    auto* instance = m_parent->instance();
    auto* profile = instance->getPackProfile();
    QStringList errors;

    if (profile == nullptr) {
        errors.append(tr("the instance has no Minecraft profile"));
    } else {
        QStringList loaders;
        for (const auto loader : profile->getModLoadersList()) {
            const auto name = ModPlatform::getModLoaderAsString(loader);
            if (!name.isEmpty()) {
                loaders.append(name);
            }
        }

        errors = policy.validateVersion(profile->getComponentVersion("net.minecraft"), loaders,
                                        profile->getComponentVersion("net.minecraftforge"));
    }

    errors.append(
        policy.validateModDirectories({ instance->modsRoot(), instance->coreModsDir(), instance->nilModsDir(), instance->jarModsDir() }));

    if (errors.isEmpty()) {
        emitSucceeded();
        return;
    }

    const auto details = errors.join('\n');
    emit logLine(tr("Project policy blocked this launch:\n%1\n").arg(details), MessageLevel::Error);
    emitFailed(tr("Launch blocked by the project policy:\n%1").arg(details));
}
