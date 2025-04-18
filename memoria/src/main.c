#include <stdio.h>
#include <utils/utilsMemoria.h>

int main() {
    // Inicializo config, logger y conexiones
    config_memoria config_data_memoria = inicializarConfiguracionMemoria();

    // genero el archivo logger
    t_log_level log_level = log_level_from_string(config_data_memoria.LOG_LEVEL);
    t_log* logger_memoria = log_create("memoria.log", "memoria", 0, log_level);

    int servidor_memoria = iniciarServidorMemoria(config_data_memoria.PUERTO_ESCUCHA);

    pthread_t hilo_kernel, hilo_cpu;
    // Pasamos la dirección de servidor_memoria a ambos hilos
    pthread_create(&hilo_cpu, NULL, gestionar_hilo_cpu, (void*)&servidor_memoria);
    pthread_create(&hilo_kernel, NULL, gestionar_hilo_kernel, (void*)&servidor_memoria);

    // Esperamos que ambos hilos terminen
    pthread_join(hilo_cpu, NULL);
    pthread_join(hilo_kernel, NULL);


    //finalizo el modulo
    log_destroy(logger_memoria);
    close(servidor_memoria);
    return 0;
}

void* gestionar_hilo_cpu(void* arg){
    int servidor_memoria = *(int*)arg;
    int cliente_CPU = esperar_cliente(servidor_memoria);

    handshake_recibidos(2, cliente_CPU);
    printf("Conectado a CPU");

    return NULL;
}

void* gestionar_hilo_kernel(void* arg){
    int servidor_memoria = *(int*)arg;
    int cliente_kernel = esperar_cliente(servidor_memoria);

    handshake_recibidos(1, cliente_kernel);
    printf("Conectado a Kernel");

    return NULL;
}