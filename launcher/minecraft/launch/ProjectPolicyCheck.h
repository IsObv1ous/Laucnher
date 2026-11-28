// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Prism Launcher - Minecraft Launcher
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, version 3.
 */

#pragma once

#include <launch/LaunchStep.h>

class ProjectPolicyCheck : public LaunchStep {
    Q_OBJECT

   public:
    explicit ProjectPolicyCheck(LaunchTask* parent) : LaunchStep(parent) {}
    ~ProjectPolicyCheck() override = default;

    void executeTask() override;
    bool canAbort() const override { return false; }
};
