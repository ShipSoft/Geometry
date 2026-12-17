// SPDX-License-Identifier: LGPL-3.0-or-later
// Copyright (C) CERN for the benefit of the SHiP Collaboration

#include "GeometryIdentity.h"

#include "GitInfo.h"

#include <array>
#include <cstddef>
#include <memory>
#include <sqlite3.h>
#include <stdexcept>
#include <string>
#include <utility>

#ifndef SHIP_GEOMETRY_VERSION
#error "SHIP_GEOMETRY_VERSION must be defined by apps/CMakeLists.txt"
#endif

namespace SHiP::geometry::identity {

namespace {

constexpr std::size_t kShortHashLength = 12;

struct CloseDatabase {
    void operator()(sqlite3* db) const { sqlite3_close(db); }
};
struct FinalizeStatement {
    void operator()(sqlite3_stmt* stmt) const { sqlite3_finalize(stmt); }
};

void check(bool ok, sqlite3* db, const std::string& dbFile) {
    if (!ok) {
        throw std::runtime_error("Could not record the geometry identity in " + dbFile + ": " +
                                 sqlite3_errmsg(db));
    }
}

}  // namespace

std::string shortId(const std::string& configuration) {
    std::string id{git_info::kCommit.substr(0, kShortHashLength)};
    if (git_info::kModified == "yes") {
        id += "-modified";
    }
    return id + "/" + configuration;
}

void write(const std::string& dbFile, const std::string& configuration,
           const std::string& subsystems) {
    sqlite3* handle = nullptr;
    // Not SQLITE_OPEN_CREATE: the geometry has to be there already.
    const int opened = sqlite3_open_v2(dbFile.c_str(), &handle, SQLITE_OPEN_READWRITE, nullptr);
    const std::unique_ptr<sqlite3, CloseDatabase> db(handle);
    check(opened == SQLITE_OK, handle, dbFile);

    const auto execute = [&](const char* sql) {
        check(sqlite3_exec(handle, sql, nullptr, nullptr, nullptr) == SQLITE_OK, handle, dbFile);
    };
    execute("BEGIN");
    execute("CREATE TABLE SHiPGeometryIdentity (key TEXT PRIMARY KEY, value TEXT NOT NULL)");

    sqlite3_stmt* prepared = nullptr;
    const int result =
        sqlite3_prepare_v2(handle, "INSERT INTO SHiPGeometryIdentity (key, value) VALUES (?, ?)",
                           -1, &prepared, nullptr);
    std::unique_ptr<sqlite3_stmt, FinalizeStatement> insert(prepared);
    check(result == SQLITE_OK, handle, dbFile);

    const std::array<std::pair<const char*, std::string>, 6> rows{{
        {"id", shortId(configuration)},
        {"commit", std::string(git_info::kCommit)},
        {"modified", std::string(git_info::kModified)},
        {"configuration", configuration},
        {"subsystems", subsystems},
        {"version", SHIP_GEOMETRY_VERSION},
    }};
    for (const auto& [key, value] : rows) {
        // A null destructor is SQLITE_STATIC: the strings outlive the step.
        const bool bound = sqlite3_bind_text(prepared, 1, key, -1, nullptr) == SQLITE_OK &&
                           sqlite3_bind_text(prepared, 2, value.c_str(), -1, nullptr) == SQLITE_OK;
        check(bound && sqlite3_step(prepared) == SQLITE_DONE, handle, dbFile);
        sqlite3_reset(prepared);
    }
    // Finalised before the commit, and before the database is closed.
    insert.reset();
    execute("COMMIT");
}

}  // namespace SHiP::geometry::identity
