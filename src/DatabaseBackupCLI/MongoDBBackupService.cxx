#include "BackupService.hxx"

#include <cstdlib>
#include <string>

int create_mongodb_backup(
    const std::string& database_name,
    const std::string& container_path
) {
    
    const std::string command =
        "docker compose exec -T mongo "
        "sh /scripts/mongo_backup.sh " +
        database_name + " " + container_path;

    return std::system(command.c_str()) == 0 ? 0 : 1;
}

int restore_mongodb_backup(
    const std::string& source_database,
    const std::string& target_database,
    const std::string& container_path
) {

    const std::string command =
        "docker compose exec -T mongo "
        "sh /scripts/mongo_restore.sh " +
        source_database + " " +
        target_database + " " +
        container_path;

    return std::system(command.c_str()) == 0 ? 0 : 1;
}