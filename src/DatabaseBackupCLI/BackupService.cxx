#include "BackupService.hxx"
#include "BackupJobRepository.hxx"
#include "BackupJob.hxx"
#include "BackupPathUtils.hxx"

#include <chrono>
#include <cstdlib>
#include <cstdint>
#include <ctime>
#include <filesystem>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>
#include <system_error>
#include <memory>
#include <vector>

namespace {

    using BackupFunction = int (*)(
        const std::string& database_name,
        const std::string& container_path);

    struct BackupDriver {
        const char* database_type;
        const char* database_environment_variable;
        const char* file_extension;
        BackupFunction create_backup;
    };

    const BackupDriver* find_backup_driver(const std::string& database_type) {
        
        static const BackupDriver drivers[] = {
            {
                "PostgreSQL",
                "DB_NAME",
                ".dump",
                create_postgresql_backup
            },
            {
                "MySQL",
                "MYSQL_BACKUP_DATABASE",
                ".sql.gz",
                create_mysql_backup
            },
            {
                "MongoDB",
                "MONGO_BACKUP_DATABASE",
                ".archive.gz",
                create_mongodb_backup
            }
        };

        for (const BackupDriver& driver : drivers) {

            if (database_type == driver.database_type)
                return &driver;
        }

        return nullptr;
    }

    bool has_suffix(const std::string& value, const std::string& suffix) {

        return value.size() >= suffix.size() &&
               value.compare(
                   value.size() - suffix.size(),
                   suffix.size(),
                   suffix) == 0;
    }

    void record_backup_failure(
        odb::pgsql::database& db,
        long long job_id,
        double started_at,
        const std::string& backup_path,
        const std::string& error_message)
    {
        record_backup_history(
            db,
            job_id,
            started_at,
            backup_path,
            "failed",
            false,
            0,
            error_message);
    }
}

int create_backup(odb::pgsql::database& db, long long job_id) {

    const std::unique_ptr<BackupJob> job(find_backup_job(db, job_id));

    if (!job) {

        std::cerr << "Backup job not found: " << job_id << '\n';
        return 1;
    }

    if (!job->is_enabled) {

        std::cerr << "Backup job is disabled: " << job_id << '\n';
        return 1;
    }

    if (job->backup_type != "full") {

        std::cerr << "Only full backups are currently supported.\n";
        return 1;
    }

    const BackupDriver* driver = find_backup_driver(job->database_type);

    if (driver == nullptr) {

        std::cerr << "Unsupported database type: " << job->database_type << '\n';
        return 1;
    }

    const char* database_name = std::getenv(driver->database_environment_variable);

    if (database_name == nullptr || !BackupPathUtils::valid_database_name(database_name)) {

        std::cerr << driver->database_environment_variable
                  << " is missing or invalid. Use letters, digits, "
                  << "and underscores only.\n";
        return 1;
    }

    std::string host_directory;
    std::string container_directory;

    if (!BackupPathUtils::make_backup_directory_paths(
        job->destination_path,
        host_directory,
        container_directory)) {

            std::cerr << "Backup destination must be inside "
                      << BackupPathUtils::backup_root << ".\n";
            return 1;
        }

    std::error_code directory_error;
    std::filesystem::create_directories(host_directory, directory_error);

    if (directory_error) {

        std::cerr 
            << "Could not create backup destination directory: "
            << directory_error.message() << '\n';
            return 1;
    }

    const std::time_t now = std::time(nullptr);
    const std::tm* local_time = std::localtime(&now);

    if (local_time == nullptr) {

        std::cerr << "Could not get the current time.\n";
        return 1;
    }

    std::ostringstream timestamp;
    timestamp << std::put_time(local_time, "%Y%m%d_%H%M%S");

    const std::string file_name = 
        "backup_job_" + std::to_string(job_id) +
        "_" + timestamp.str() + 
        driver->file_extension;

    const std::string container_path =
        container_directory + "/" + file_name;

    const std::string host_path =
        host_directory + "/" + file_name;

    const double started_at =
        std::chrono::duration<double>(
            std::chrono::system_clock::now().time_since_epoch()).count();

    const int result = driver->create_backup(database_name, container_path);

    if (result != 0) {

        record_backup_failure(
            db,
            job_id,
            started_at,
            host_path,
            "Database backup command exited with a non-zero status");

        std::cerr << job->database_type
                  << " backup failed. Check Docker and the database service.\n";
        return 1;
    }

    std::error_code file_error;
    const std::uintmax_t file_size =
        std::filesystem::file_size(host_path, file_error);

    if (file_error) {

        record_backup_failure(
            db,
            job_id,
            started_at,
            host_path,
            "Could not read the backup file size");

        std::cerr << "Backup file size could not be read.\n";
        return 1;
        
    }

        record_backup_history(
            db,
            job_id,
            started_at,
            host_path,
            "success",
            true,
            static_cast<unsigned long long>(file_size),
            "");

        std::cout << job->database_type
              << " backup created for job " << job_id
              << ": " << host_path
              << " (" << file_size << " bytes)\n";

    return 0;
}

int create_all_backups(odb::pgsql::database& db) {

    const std::vector<long long> job_ids = enabled_backup_job_ids(db);

    if (job_ids.empty()) {

        std::cout << "No enabled backup jobs found.\n";
        return 0;
    }

    int failed_jobs = 0;

    for (long long job_id : job_ids) {

        std::cout << "Starting backup job " << job_id << "...\n";

        if (create_backup(db, job_id) != 0) {

            ++failed_jobs;
        }
    }

    if (failed_jobs != 0) {

        std::cerr << failed_jobs << " backup job(s) failed.\n";
        return 1;
    }

    return 0;
}

int restore_backup(
    const std::string& database_type,
    const std::string& file_name,
    const std::string& target_database
) {

    if (!BackupPathUtils::valid_backup_filename(file_name)) {

        std::cerr << "Invalid backup file path or extension.\n";
        return 1;
    }

    if (!BackupPathUtils::valid_database_name(target_database)) {

        std::cerr << "Invalid target database name.\n";
        return 1;
    }

    const std::string container_path = "/backups/" + file_name;

    int result = 1;

    if (database_type == "PostgreSQL") {

        if (!has_suffix(file_name, ".dump")) {

            std::cerr << "PostgreSQL restore requires a .dump file.\n";
            return 1;
        }

        result = restore_postgresql_backup(target_database, container_path);
    }
    else if (database_type == "MySQL") {

        if (!has_suffix(file_name, ".sql.gz")) {

            std::cerr << "MySQL restore requires a .sql.gz file.\n";
            return 1;
        }

        result = restore_mysql_backup(target_database, container_path);
    }
    else if (database_type == "MongoDB") {

        if (!has_suffix(file_name, ".archive.gz")) {

            std::cerr << "MongoDB restore requires an .archive.gz file.\n";
            return 1;
        }

        const char* source_database =
            std::getenv("MONGO_BACKUP_DATABASE");

        if (source_database == nullptr ||
            !BackupPathUtils::valid_database_name(source_database)) {

            std::cerr
                << "Set MONGO_BACKUP_DATABASE to the source database name "
                << "used when creating the MongoDB backup.\n";
            return 1;
        }

        result = restore_mongodb_backup(source_database, target_database, container_path);
    }
    else {

        std::cerr
            << "Unsupported database type. Use PostgreSQL, MySQL, or MongoDB.\n";
        return 1;
    }

    if (result != 0) {

        std::cerr
            << "Restore failed. Check that the dump exists and the target "
            << "database is available.\n";
        return 1;
    }

    std::cout << database_type
              << " restore completed into database: "
              << target_database << '\n';
    return 0;
}