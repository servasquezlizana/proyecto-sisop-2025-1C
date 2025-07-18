#include <stdio.h>
#include <utils/utilsMemoria.h>

// Variables globales

t_dictionary* pseudocodigo;
t_log* logger_memoria;
pthread_mutex_t pseudocodigo_mtx;
void* memoria_principal;
config_memoria config_data_memoria;


int main() {
    config_data_memoria = inicializarConfiguracionMemoria();

    t_log_level log_level = log_level_from_string(config_data_memoria.LOG_LEVEL);
    logger_memoria = log_create("memoria.log", "memoria", 1, log_level);

    inicializar_estructuras_memoria();
    memoria_principal = malloc(config_data_memoria.TAM_MEMORIA);

    FILE* archivo_swap = fopen("swapfile.bin", "ab+");
    
    log_info(logger_memoria, "swapfile.bin verificado o creado correctamente");

    int servidor_memoria_K = iniciarServidorMemoria(config_data_memoria.PUERTO_ESCUCHA);
    int servidor_memoria_CPU = iniciarServidorMemoria(config_data_memoria.PUERTO_ESCUCHA);

    log_info(logger_memoria, "Servidor CPU iniciado en el puerto %d", config_data_memoria.PUERTO_ESCUCHA);
    log_info(logger_memoria, "Servidor Kernel iniciado en el puerto %d", config_data_memoria.PUERTO_ESCUCHA);

    pseudocodigo = dictionary_create();
    pthread_mutex_init(&pseudocodigo_mtx, NULL);

    pthread_t hilo_kernel;
    pthread_create(&hilo_kernel, NULL, gestionar_hilo_kernel, (void*)&servidor_memoria_K);

    // Hilo para aceptar múltiples CPUs
    while (1) {
        int* cliente_CPU = malloc(sizeof(int));
        *cliente_CPU = esperar_cliente(servidor_memoria_CPU, logger_memoria);

        pthread_t hilo_cpu;
        pthread_create(&hilo_cpu, NULL, gestionar_hilo_cpu, cliente_CPU);
        pthread_detach(hilo_cpu);
    }

    pthread_join(hilo_kernel, NULL);

    log_destroy(logger_memoria);
    free(memoria_principal);
    close(servidor_memoria_CPU);
    close(servidor_memoria_K);
    fclose(archivo_swap);
    return 0;
}

void* gestionar_hilo_cpu(void* arg){
    int cliente_CPU = *(int*)arg;
    free(arg);

    handshake_recibidos(2, cliente_CPU);
    log_info(logger_memoria, "Conectado CPU - FD: %d", cliente_CPU);

    while(1){
        t_paquete_CPU* paquete = recibir_paquete_cpu(cliente_CPU);
        int bytes_recibidos = recv(cliente_CPU, &paquete, sizeof(t_paquete_CPU), 0);

        if(bytes_recibidos <= 0){
            log_warning(logger_memoria, "CPU FD %d desconectado", cliente_CPU);
            break;
        }

        t_operaciones_cpu operacion = paquete->codigo_operacion;

        switch (operacion) {
            case P_INSTRUCCION:
                enviar_instruccion(cliente_CPU, paquete, logger_memoria);
                break;
            case TAM_PAGS:
                enviar_configuracion_a_cpu(cliente_CPU);
            break;
            case R_MEM:
                recibir_lectura_memoria(cliente_CPU, paquete);
                break;
            case W_MEM:
                recibir_escritura_memoria(cliente_CPU, paquete);
                break;
            case PAG_COMPLETA:
                recibir_pagina_completa(cliente_CPU, paquete);
                break;
            case PAGINA:
                recibir_pagina(cliente_CPU, paquete);
                break;
            case MARCO:
                recibir_marco(cliente_CPU, paquete);
                break;
            case ACTUALIZAR_MEM:
                recibir_actualizar_memoria(cliente_CPU, paquete);
                break;
        }

        free(paquete->buffer->stream);
        free(paquete->buffer);
        free(paquete);
    }

    close(cliente_CPU);
    return NULL;
}

void* gestionar_hilo_kernel(void* arg){
    int servidor_memoria = *(int*)arg;
    int cliente_kernel = esperar_cliente(servidor_memoria, logger_memoria);
    recibirHandshake(1,3,cliente_kernel);

    log_info(logger_memoria, "Servidor %d conectado con el Kernel %d", servidor_memoria, cliente_kernel);
    log_info(logger_memoria, "## Kernel conectado - FD del socket %d", cliente_kernel);
    t_paquete_kernel* paquete; 
    while(1){

        int cliente_kernel1 = esperar_cliente(servidor_memoria, logger_memoria);
        paquete = recibir_paquete_kernel(cliente_kernel1);
        t_operaciones_kernel operacion = paquete->codigo_operacion;
        log_info(logger_memoria, "cod op: %d", operacion);

    switch (operacion) {
        case CREACION_PROCESO:
            procesar_creacion_proceso(paquete, cliente_kernel1);
            close(cliente_kernel1);
            break;
        case FINALIZACION_PROCESO:
            procesar_finalizacion_proceso(paquete, cliente_kernel1);
            close(cliente_kernel1);
            break;
        case SUSPENCION_PROCESO:
            procesar_suspension_proceso(paquete, cliente_kernel1);
            close(cliente_kernel1);
            break;
        case DES_SUSPENCION_PROCESO:
            procesar_desuspension_proceso(paquete,cliente_kernel1);
            close(cliente_kernel1);
            break;
        case MEMORY_DUMP:
            dump_memoria();
            close(cliente_kernel1);
            break;
    }
    }
    free(paquete->buffer->stream);
    free(paquete->buffer);
    free(paquete);
    return NULL;
}