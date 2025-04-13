#include <stdio.h>
#include <utils/utilsMemoria.h>

int main() {
    config_memoria config_data_memoria = inicializarConfiguracionMemoria();

    t_log_level log_level = log_level_from_string(config_data_memoria.LOG_LEVEL);
    t_log* logger_memoria = log_create("memoria.log", "memoria", 0, log_level);

    log_destroy(logger_memoria);
    return 0;
}
