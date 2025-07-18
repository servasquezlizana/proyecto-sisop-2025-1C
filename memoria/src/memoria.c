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

void* gestionar_hilo_kernel() {
    int servidor_memoria_Kernel = iniciarServidorMemoria(config_data_memoria.PUERTO_ESCUCHA);
    log_info(logger_memoria, "Servidor %d de Memoria escuchando en puerto %d", servidor_memoria_Kernel, config_data_memoria.PUERTO_ESCUCHA);
    int cliente_kernel = esperar_cliente(servidor_memoria_Kernel, logger_memoria);
    log_info(logger_memoria, "Kernel conectado (FD=%d)", cliente_kernel);
    recibirHandshake(1, 3, cliente_kernel); 
    close(cliente_kernel); // Conexión efímera

    while (1)
    {
        cliente_kernel = esperar_cliente(servidor_memoria_Kernel, logger_memoria);
        t_paquete_kernel* paquete = recibir_paquete_kernel(cliente_kernel);
        
        if (!paquete) {
            log_warning(logger_memoria, "Error recibiendo paquete del Kernel (fd=%d)", cliente_kernel);
            close(cliente_kernel);
            return NULL;
        }

        t_operaciones_kernel operacion = paquete->codigo_operacion;

        switch (operacion) {
            case CREACION_PROCESO:
                procesar_creacion_proceso(paquete, cliente_kernel); break;
            case FINALIZACION_PROCESO:
                procesar_finalizacion_proceso(paquete, cliente_kernel); break;
            case SUSPENCION_PROCESO:
                procesar_suspension_proceso(paquete, cliente_kernel); break;
            case DES_SUSPENCION_PROCESO:
                procesar_desuspension_proceso(paquete, cliente_kernel); break;
            case MEMORY_DUMP:
                dump_memoria(); break;
            default:
                log_warning(logger_memoria, "Código de operación desconocido: %d", operacion); break;
        }
    
        free(paquete->buffer->stream);
        free(paquete->buffer);
        free(paquete);
        close(cliente_kernel); // Conexión efímera
    }
    close(servidor_memoria_Kernel);
    return NULL;
}

void iniciar_conexiones()
{
    pthread_t hilo_kernel;
    pthread_create(&hilo_kernel, NULL, gestionar_hilo_kernel, NULL);
    
    sleep(3);

    int servidor_memoria_cpu = iniciarServidorMemoria(config_data_memoria.PUERTO_ESCUCHA);
    log_info(logger_memoria, "Servidor %d de Memoria escuchando en puerto %d", servidor_memoria_cpu, config_data_memoria.PUERTO_ESCUCHA);
    int cliente_cpu = esperar_cliente(servidor_memoria_cpu, logger_memoria);
    log_info(logger_memoria, "Kernel conectado (FD=%d)", cliente_cpu);
    enviarHandshake(2, 3, cliente_cpu); 
    while (1) {
        int cliente_cpu = esperar_cliente(servidor_memoria_cpu, logger_memoria);
        pthread_t hilo_cpu;
        pthread_create(&hilo_cpu, NULL, gestionar_hilo_cpu, (void*)&cliente_cpu);
        pthread_detach(hilo_cpu);
    }
    pthread_join(hilo_kernel, NULL);
    close(servidor_memoria_cpu);
}

int main() {
    config_data_memoria = inicializarConfiguracionMemoria();

    t_log_level log_level = log_level_from_string(config_data_memoria.LOG_LEVEL);
    logger_memoria = log_create("memoria.log", "memoria", 1, log_level);

    //Primero trabajemos las conexiones
    pthread_t hilo_conexiones;
    pthread_create(&hilo_conexiones, NULL,(void*)iniciar_conexiones, NULL);
    pthread_join(hilo_conexiones, NULL);

    inicializar_estructuras_memoria();
    memoria_principal = malloc(config_data_memoria.TAM_MEMORIA);

    FILE* archivo_swap = fopen(config_data_memoria.PATH_SWAPFILE, "ab+");
    log_info(logger_memoria, "swapfile.bin verificado o creado correctamente");

    pseudocodigo = dictionary_create();
    pthread_mutex_init(&pseudocodigo_mtx, NULL);

    log_destroy(logger_memoria);
    free(memoria_principal);
    fclose(archivo_swap);
    return 0;
}