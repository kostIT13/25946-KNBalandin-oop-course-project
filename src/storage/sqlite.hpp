#pragma once

#ifdef USE_WINSQLITE
#include <winsqlite/winsqlite3.h>
#else
#include <sqlite3.h>
#endif

#include <stdexcept>
#include <string>

namespace brackets {

inline void check(sqlite3* db, int result) {
    if (result != SQLITE_OK)
        throw std::runtime_error(std::string("SQLite: ") + sqlite3_errmsg(db));
}

inline void execute(sqlite3* db, const char* sql) {
    check(db, sqlite3_exec(db, sql, nullptr, nullptr, nullptr));
}

class Statement {
public:
    Statement(sqlite3* db, const char* sql) : db_(db) {
        check(db_, sqlite3_prepare_v2(db_, sql, -1, &stmt_, nullptr));
    }

    ~Statement() { sqlite3_finalize(stmt_); }
    Statement(const Statement&) = delete;
    Statement& operator=(const Statement&) = delete;

    void bind(int index, int value) { check(db_, sqlite3_bind_int(stmt_, index, value)); }
    void bind(int index, const std::string& value) {
        check(db_, sqlite3_bind_text(stmt_, index, value.c_str(), -1, SQLITE_TRANSIENT));
    }
    void bindNull(int index) { check(db_, sqlite3_bind_null(stmt_, index)); }
    int integer(int column) const { return sqlite3_column_int(stmt_, column); }
    std::string text(int column) const {
        return reinterpret_cast<const char*>(sqlite3_column_text(stmt_, column));
    }

    bool next() {
        const int result = sqlite3_step(stmt_);
        if (result == SQLITE_ROW) return true;
        if (result == SQLITE_DONE) return false;
        check(db_, result);
        return false;
    }

    void run() {
        if (next()) throw std::logic_error("Unexpected SQLite result row");
    }

private:
    sqlite3* db_;
    sqlite3_stmt* stmt_ = nullptr;
};

void upgradeSchema(sqlite3* db, int version);

} // namespace brackets
