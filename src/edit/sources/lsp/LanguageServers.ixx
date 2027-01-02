/*
 * GNU LGPL v3 with AI Restrictions
 * Copyright (c) 2026-present, Henri Michelon
 *
 * This software is licensed under the GNU Lesser General Public
 * License version 3 (LGPL v3), with additional restrictions
 * prohibiting its use for training or improving artificial
 * intelligence and machine learning systems.
 *
 * Commercial use, modification, and redistribution are permitted,
 * subject to the terms and conditions of the license.
 *
 * This software is provided "AS IS", without warranty of any kind.
 *
 * See the LICENSE file at the root of this repository for
 * the complete license terms and conditions.
 */

export module etabli.edit.sources.lsp_servers;

import std;
import etabli.edit.sources.lsp_client;
import etabli.edit.sources.lsp_types;
import etabli.event_subscriptions;
import etabli.types;

export namespace etabli::edit {
    class LanguageServers {
    public:
        LanguageServers();
        ~LanguageServers();
        void configure(
            std::map<
                std::string,
                std::vector<std::string>> commands);
        std::shared_ptr<LanguageClient> forFile(
            const std::filesystem::path &root,
            const std::filesystem::path &path,
            unique_id windowId);

        std::vector<std::shared_ptr<LanguageClient>> getWorkspaceClients(const std::filesystem::path &root) const {
            std::vector<std::shared_ptr<LanguageClient>> result;
            for (const auto &[key, client] : clients) {
                if (key.first == root && client->isRunning()) {
                    result.push_back(client);
                }
            }
            return result;
        }

    private:
        std::map<std::string, std::vector<std::string>> commands;
        std::map<std::pair<std::filesystem::path, std::string>, std::shared_ptr<LanguageClient>> clients;
        std::stop_source installationStop;
        std::set<std::string> attemptedInstallations;
        std::map<std::string, std::future<void>> installations;
        std::map<std::string, std::set<std::tuple<unique_id, std::filesystem::path, std::filesystem::path>>>
            pendingDocuments;
        EventSubscriptions subscriptions;

        void requestInstallation(
            const std::string &name,
            const std::filesystem::path &node);
        void updateInstallations();
    };
}
