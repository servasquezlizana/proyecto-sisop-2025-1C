#include <stdio.h>
#include <utils/utilsMemoria.h>

t_log* logger_memoria;

int main() {
    // Inicializo config, logger y conexiones
    config_memoria config_data_memoria = inicializarConfiguracionMemoria();

    // genero el archivo logger
    t_log_level log_level = log_level_from_string(config_data_memoria.LOG_LEVEL);
    logger_memoria = log_create("memoria.log", "memoria", 0, log_level);

    int servidor_memoria_K = iniciarServidorMemoria(config_data_memoria.PUERTO_ESCUCHA);
    int servidor_memoria_CPU = iniciarServidorMemoria(config_data_memoria.PUERTO_ESCUCHA);


    log_info(logger_memoria, "Servidor CPU %d iniciado en el puerto %d",servidor_memoria_CPU ,config_data_memoria.PUERTO_ESCUCHA);
    log_info(logger_memoria, "Servidor Kernel %d iniciado en el puerto %d",servidor_memoria_K ,config_data_memoria.PUERTO_ESCUCHA);


    pthread_t hilo_kernel, hilo_cpu;
    
    // Pasamos la dirección de servidor_memoria a ambos hilos
    pthread_create(&hilo_cpu, NULL, gestionar_hilo_cpu, (void*)&servidor_memoria_CPU);
    pthread_create(&hilo_kernel, NULL, gestionar_hilo_kernel, (void*)&servidor_memoria_K);

    // Esperamos que ambos hilos terminen
    pthread_join(hilo_cpu, NULL);
    pthread_join(hilo_kernel, NULL);


    //finalizo el modulo
    log_destroy(logger_memoria);
    close(servidor_memoria_CPU);
    close(servidor_memoria_K);
    return 0;
}

void* gestionar_hilo_cpu(void* arg){
    int servidor_memoria = *(int*)arg;
    int cliente_CPU = esperar_cliente(servidor_memoria, logger_memoria);
    
    handshake_recibidos(2, cliente_CPU);
    log_info(logger_memoria, "Servidor %d conectado con el CPU %d", servidor_memoria, cliente_CPU);

    return NULL;
}

void* gestionar_hilo_kernel(void* arg){
    int servidor_memoria = *(int*)arg;
    int cliente_kernel = esperar_cliente(servidor_memoria, logger_memoria);

    handshake_recibidos(1, cliente_kernel);
    log_info(logger_memoria, "Servidor %d conectado con el KernelSSS %d", servidor_memoria, cliente_kernel);

    return NULL;
}