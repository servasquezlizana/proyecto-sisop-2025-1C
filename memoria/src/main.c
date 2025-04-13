#include <stdio.h>
#include <utils/utilsMemoria.h>

int main() {
    config_memoria config_data_memoria = inicializarConfiguracionMemoria();

    // genero el archivo logger
    t_log_level log_level = log_level_from_string(config_data_memoria.LOG_LEVEL);
    t_log* logger_memoria = log_create("memoria.log", "memoria", 0, log_level);
    
    //Inicializo la conexion para CPU y KERNEL

	int server_memoria = iniciarServidorMemoria(config_data_memoria.PUERTO_ESCUCHA, logger_memoria);
	int cliente_memoria = esperar_cliente(server_memoria);

    //finalizo el modulo
    log_destroy(logger_memoria);
    close(server_memoria);
    return 0;
}
