#pragma once

#include <string>
#include <vector>
#include <map>
#include <iostream>
#include <mutex>
#include <filesystem>
#include <stdexcept>

// 包含 C 语言标准库，防止 sqlite3.h 依赖缺失
#include <stdio.h>
#include <stdlib.h>

// 包含 SQLite3 头文件
#include "sqlite3.h"

// 检查是否成功包含
#ifndef SQLITE_OK
#error "FATAL: sqlite3.h not properly included or SQLITE_OK not defined. Please ensure sqlite3.h is in the same directory."
#endif

namespace O3S {
    namespace DB {

        /**
         * @brief 数据库操作处理类
         */
        class DatabaseHandler {
        private:
            // 使用 struct 关键字显式声明，防止类型未定义错误
            struct sqlite3* _db = nullptr;
            std::string _dbPath;
            std::mutex _mutex;
            bool _isConnected = false;

        public:
            /**
             * @brief 构造函数
             */
            DatabaseHandler(const std::string& dbPath) : _dbPath(dbPath) {
            }

            /**
             * @brief 析构函数
             */
            ~DatabaseHandler() {
                Close();
            }

            /**
             * @brief 打开数据库连接
             */
            bool Open() {
                std::lock_guard<std::mutex> lock(_mutex);
                if (_isConnected) return true;

                std::filesystem::path path(_dbPath);
                if (path.has_parent_path()) {
                    std::error_code ec;
                    std::filesystem::create_directories(path.parent_path(), ec);
                    if (ec) {
                        std::cerr << "[Database] Error creating directories: " << ec.message() << std::endl;
                    }
                }

                // 强制类型转换或直接调用
                int rc = sqlite3_open(_dbPath.c_str(), &_db);
                if (rc) {
                    if (_db) {
                        std::cerr << "[Database] Error opening database: " << sqlite3_errmsg(_db) << std::endl;
                        sqlite3_close(_db);
                    } else {
                        std::cerr << "[Database] Error opening database: Unknown error (db is null)" << std::endl;
                    }
                    _db = nullptr;
                    return false;
                }

                _isConnected = true;
                std::cout << "[Database] Successfully opened database: " << _dbPath << std::endl;
                return true;
            }

            /**
             * @brief 关闭数据库连接
             */
            void Close() {
                std::lock_guard<std::mutex> lock(_mutex);
                if (_db) {
                    sqlite3_close(_db);
                    _db = nullptr;
                    _isConnected = false;
                    std::cout << "[Database] Database closed." << std::endl;
                }
            }

            /**
             * @brief 执行非查询 SQL 语句
             */
            bool Execute(const std::string& sql) {
                std::lock_guard<std::mutex> lock(_mutex);
                if (!_isConnected || !_db) {
                    std::cerr << "[Database] Error: Database not connected." << std::endl;
                    return false;
                }

                char* zErrMsg = 0;
                int rc = sqlite3_exec(_db, sql.c_str(), nullptr, 0, &zErrMsg);

                if (rc != SQLITE_OK) {
                    std::cerr << "[Database] SQL Error: " << (zErrMsg ? zErrMsg : "Unknown") << std::endl;
                    std::cerr << "[Database] SQL: " << sql << std::endl;
                    if (zErrMsg) sqlite3_free(zErrMsg);
                    return false;
                }

                return true;
            }

            using Row = std::map<std::string, std::string>;
            using Result = std::vector<Row>;

            /**
             * @brief 执行查询 SQL 语句
             */
            Result Query(const std::string& sql) {
                std::lock_guard<std::mutex> lock(_mutex);
                Result result;

                if (!_isConnected || !_db) {
                    std::cerr << "[Database] Error: Database not connected." << std::endl;
                    return result;
                }

                struct sqlite3_stmt* stmt = nullptr;
                int rc = sqlite3_prepare_v2(_db, sql.c_str(), -1, &stmt, nullptr);
                
                if (rc != SQLITE_OK) {
                    std::cerr << "[Database] Prepare Error: " << sqlite3_errmsg(_db) << std::endl;
                    return result;
                }

                int colCount = sqlite3_column_count(stmt);

                while ((rc = sqlite3_step(stmt)) == SQLITE_ROW) {
                    Row row;
                    for (int i = 0; i < colCount; i++) {
                        const char* colName = sqlite3_column_name(stmt, i);
                        const char* colVal = (const char*)sqlite3_column_text(stmt, i);
                        
                        row[colName ? colName : ""] = colVal ? colVal : "";
                    }
                    result.push_back(row);
                }

                if (rc != SQLITE_DONE) {
                    std::cerr << "[Database] Step Error: " << sqlite3_errmsg(_db) << std::endl;
                }

                sqlite3_finalize(stmt);
                return result;
            }

            bool BeginTransaction() {
                return Execute("BEGIN TRANSACTION;");
            }

            bool Commit() {
                return Execute("COMMIT;");
            }

            bool Rollback() {
                return Execute("ROLLBACK;");
            }
        };
    }
}
