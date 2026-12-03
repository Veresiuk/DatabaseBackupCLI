#include "BackupService.hxx"
#include "BackupPathUtils.hxx"

#include <cstdlib>
#include <iostream>
#include <string>
#include <cctype>

int create_postgresql_backup(
    const std::string& database_name,
    const std::string& container_path
) {
    const char* database_user = std::getenv("DB_USER");

    if (database_user == nullptr || !BackupPathUtils::valid_database_name(database_user)) {

        std::cerr << "DB_USER is missing or invalid.\n";
        return 1;
    }

    const std::string command =
        "docker compose exec -T db pg_dump "
        "-U " + std::string(database_user) +
        " -d " + database_name +
        " -Fc -f " + container_path;

    return std::system(command.c_str()) == 0 ? 0 : 1;
}

int restore_postgresql_backup(
    const std::string& target_database,
    const std::string& container_path
) {
    const char* database_user = std::getenv("DB_USER");

    if (database_user == nullptr || !BackupPathUtils::valid_database_name(database_user)) {

        std::cerr << "DB_USER is missing or invalid.\n";
        return 1;
    }

    const std::string command =
        "docker compose exec -T db pg_restore "
        "--exit-on-error "
        "-U " + std::string(database_user) +
        " -d " + target_database +
        " " + container_path;

    return std::system(command.c_str()) == 0 ? 0 : 1;
}

bool valid_postgres_cluster_backup_id(const std::string& backup_id) {
    
    const bool is_full = backup_id.compare(0, 5, "full_") == 0;
    const bool is_incremental = backup_id.compare(0, 12, "incremental_") == 0;

    const std::size_t prefix_size = is_full ? 5 : 12;
    const std::size_t expected_size = prefix_size + 16;

    if ((!is_full && !is_incremental) || backup_id.size() != expected_size) {

        return false;
    }

    const std::size_t timestamp_start = prefix_size;

    for (std::size_t i = 0; i < 8; ++i) {

        if (!std::isdigit(static_cast<unsigned char>(backup_id[timestamp_start + i]))) {

            return false;
        }
    }

    if (backup_id[timestamp_start + 8] != 'T') {

        return false;
    }

    for (std::size_t i = 9; i < 15; ++i) {

        if (!std::isdigit(static_cast<unsigned char>(backup_id[timestamp_start + i]))) {

            return false;
        }
    }

    return backup_id[timestamp_start + 15] == 'Z';
}

int create_postgres_cluster_backup(const std::string& mode) {

    if (mode != "full" && mode != "incremental") {

        std::cerr << "Backup mode must be full or incremental.\n";
        return 1;
    }

    const std::string command =
        "docker compose exec -T db "
        "bash /scripts/postgres_cluster_backup.sh " + mode;

    if (std::system(command.c_str()) != 0) {

        std::cerr << "PostgreSQL cluster backup failed.\n";
        return 1;
    }

    return 0;
}

int combine_postgres_cluster_backup(const std::string& backup_id) {

    if (!valid_postgres_cluster_backup_id(backup_id)) {

        std::cerr << "Invalid cluster backup ID.\n";
        return 1;
    }

    const std::string command =
         "docker compose exec -T db "
        "bash /scripts/postgres_cluster_combine.sh " + backup_id;

    if (std::system(command.c_str()) != 0) {

        std::cerr << "Could not combine PostgreSQL cluster backups.\n";
        return 1;
    }

    return 0;
}

int prune_postgres_cluster_backups(unsigned int keep_full_chains, bool apply) {

    if (keep_full_chains == 0 || keep_full_chains > 999) {

        std::cerr << "Keep count must be between 1 and 999.\n";
        return 1;
    }

    std::string command = 
        "docker compose exec -T db bash "
        "/scripts/postgres_cluster_retention.sh " +
        std::to_string(keep_full_chains);

    if (apply) {
        command += " --apply";
    }

    if (std::system(command.c_str()) != 0) {
        std::cerr << "PostgreSQL cluster retention command failed.\n";
        return 1;
    }

    return 0;
}

int test_postgres_cluster_restore(const std::string& backup_id) {

    if (!valid_postgres_cluster_backup_id(backup_id)) {

        std::cerr << "Invalid cluster backup ID.\n";
        return 1;
    }

    const std::string command = 
        "docker compose exec -T db "
        "bash /scripts/postgres_cluster_restore_test.sh " + backup_id;

    if (std::system(command.c_str()) != 0) {

        std::cerr << "PostgreSQL cluster restore test failed.\n";
        return 1;
    }

    return 0;
}