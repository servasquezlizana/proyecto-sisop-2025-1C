#include "utilsMemoria.h"

config_memoria inicializarConfiguracionMemoria(){
    // creo el config
    t_config* memoria_config = config_create("./memoria.config");
    config_memoria config_data_memoria;

    //inicializo las variables de config
    config_data_memoria.PUERTO_ESCUCHA = config_get_int_value(memoria_config, "PUERTO_ESCUCHA");
    config_data_memoria.TAM_MEMORIA = config_get_int_value(memoria_config, "TAM_MEMORIA");
    config_data_memoria.TAM_PAGINA = config_get_int_value(memoria_config, "TAM_PAGINA");
    config_data_memoria.ENTRADAS_POR_TABLA = config_get_int_value(memoria_config, "ENTRADAS_POR_TABLA");
    config_data_memoria.CANTIDAD_NIVELES = config_get_int_value(memoria_config, "CANTIDAD_NIVELES");
    config_data_memoria.RETARDO_MEMORIA = config_get_int_value(memoria_config, "RETARDO_MEMORIA");
    config_data_memoria.PATH_SWAPFILE = strdup(config_get_string_value(memoria_config, "PATH_SWAPFILE"));
    config_data_memoria.RETARDO_SWAP = config_get_int_value(memoria_config, "RETARDO_SWAP");
    config_data_memoria.LOG_LEVEL = strdup(config_get_string_value(memoria_config, "LOG_LEVEL"));
    config_data_memoria.DUMP_PATH = strdup(config_get_string_value(memoria_config, "DUMP_PATH"));
    
    config_destroy(memoria_config);

    return config_data_memoria;
};
