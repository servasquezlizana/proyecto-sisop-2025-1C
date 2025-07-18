#include <stdio.h>
#include <utils/utilsMemoria.h>

// Variables globales
t_dictionary* pseudocodigo;
t_log* logger_memoria;
pthread_mutex_t pseudocodigo_mtx;
void* memoria_principal;
config_memoria config_data_memoria;

void* gestionar_hilo_cpu(void* arg) {
    int cliente_CPU = *(int*)arg;
    free(arg);

    log_info(logger_memoria, "Conectado CPU - FD: %d", cliente_CPU);

    while (1) {
        t_paquete_CPU* paquete = recibir_paquete_cpu(cliente_CPU);
        if (!paquete) break;

        t_operaciones_cpu operacion = paquete->codigo_operacion;

        switch (operacion) {
            case P_INSTRUCCION:
                enviar_instruccion(cliente_CPU, paquete, logger_memoria); break;
            case TAM_PAGS:
                enviar_configuracion_a_cpu(cliente_CPU); break;
            case R_MEM:
                recibir_lectura_memoria(cliente_CPU, paquete); break;
            case W_MEM:
                recibir_escritura_memoria(cliente_CPU, paquete); break;
            case PAG_COMPLETA:
                recibir_pagina_completa(cliente_CPU, paquete); break;
            case PAGINA:
                recibir_pagina(cliente_CPU, paquete); break;
            case MARCO:
                recibir_marco(cliente_CPU, paquete); break;
            case ACTUALIZAR_MEM:
                recibir_actualizar_memoria(cliente_CPU, paquete); break;
        }

        free(paquete->buffer->stream);
        free(paquete->buffer);
        free(paquete);
    }

    log_warning(logger_memoria, "CPU desconectado (FD=%d)", cliente_CPU);
    close(cliente_CPU);
    return NULL;
}

void* gestionar_hilo_kernel(void* arg) {
    int cliente_fd = *(int*)arg;
    free(arg);

    log_info(logger_memoria, "Kernel conectado (FD=%d)", cliente_fd);

    t_paquete_kernel* paquete = recibir_paquete_kernel(cliente_fd);
    if (!paquete) {
        log_warning(logger_memoria, "Error recibiendo paquete del Kernel (fd=%d)", cliente_fd);
        close(cliente_fd);
        return NULL;
    }

    t_operaciones_kernel operacion = paquete->codigo_operacion;

    switch (operacion) {
        case CREACION_PROCESO:
            procesar_creacion_proceso(paquete, cliente_fd); break;
        case FINALIZACION_PROCESO:
            procesar_finalizacion_proceso(paquete, cliente_fd); break;
        case SUSPENCION_PROCESO:
            procesar_suspension_proceso(paquete, cliente_fd); break;
        case DES_SUSPENCION_PROCESO:
            procesar_desuspension_proceso(paquete, cliente_fd); break;
        case MEMORY_DUMP:
            dump_memoria(); break;
        default:
            log_warning(logger_memoria, "Código de operación desconocido: %d", operacion); break;
    }

    free(paquete->buffer->stream);
    free(paquete->buffer);
    free(paquete);
    close(cliente_fd); // Conexión efímera
    return NULL;
}


void* atender_conexion_entrante(void* arg) {
    int cliente_fd = *(int*)arg;
    int* fd = malloc(sizeof(int));
    *fd = cliente_fd;
    free(arg);

    int id_modulo;
    // El cliente (Kernel o CPU) debe enviar su ID justo después de conectar.
    recv(cliente_fd, &id_modulo, sizeof(int), MSG_WAITALL);

    if (id_modulo == 1 ){ // ID_KERNEL es 1
        log_info(logger_memoria, "Cliente identificado como KERNEL (FD: %d).", cliente_fd);
        // Aquí podrías lanzar gestionar_hilo_kernel pasándole el socket
        // OJO: Kernel es una sola conexión, así que quizás no necesite un hilo separado
        pthread_t hilo_kernel;
        pthread_create(&hilo_kernel, NULL, gestionar_hilo_kernel, (void*)fd);
        pthread_detach(hilo_kernel);    

    } else if (id_modulo == 2) { // ID_CPU es 2
        log_info(logger_memoria, "Cliente identificado como CPU (FD: %d).", cliente_fd);
        // Lanzamos el hilo para esta CPU
        pthread_t hilo_cpu;
        pthread_create(&hilo_cpu, NULL, gestionar_hilo_cpu, (void*)(intptr_t)fd);
        pthread_detach(hilo_cpu);

    } else {
        log_error(logger_memoria, "Cliente desconocido (ID: %d). Cerrando conexión.", id_modulo);
        close(cliente_fd);
    }
    return NULL;
}



int main() {
    config_data_memoria = inicializarConfiguracionMemoria();

    t_log_level log_level = log_level_from_string(config_data_memoria.LOG_LEVEL);
    logger_memoria = log_create("memoria.log", "memoria", 1, log_level);

    inicializar_estructuras_memoria();
    memoria_principal = malloc(config_data_memoria.TAM_MEMORIA);

    FILE* archivo_swap = fopen(config_data_memoria.PATH_SWAPFILE, "ab+");
    log_info(logger_memoria, "swapfile.bin verificado o creado correctamente");

    int servidor_memoria = iniciarServidorMemoria(config_data_memoria.PUERTO_ESCUCHA);
    log_info(logger_memoria, "Servidor de Memoria escuchando en puerto %d", config_data_memoria.PUERTO_ESCUCHA);

    pseudocodigo = dictionary_create();
    pthread_mutex_init(&pseudocodigo_mtx, NULL);

    while (1) {
        int* cliente_fd = malloc(sizeof(int));
        *cliente_fd = esperar_cliente(servidor_memoria, logger_memoria);
        pthread_t hilo_atencion;
        pthread_create(&hilo_atencion, NULL, atender_conexion_entrante, cliente_fd);
        pthread_detach(hilo_atencion);
    }

    log_destroy(logger_memoria);
    free(memoria_principal);
    close(servidor_memoria);
    fclose(archivo_swap);
    return 0;
}