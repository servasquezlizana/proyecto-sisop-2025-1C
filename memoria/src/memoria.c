#include <stdio.h>
#include <utils/utilsMemoria.h>

// Variables globales
t_dictionary *pseudocodigo;
t_log *logger_memoria;
pthread_mutex_t pseudocodigo_mtx;
void *memoria_principal;
config_memoria config_data_memoria;
t_dictionary* paginas_en_swap;
t_dictionary* tablas_por_pid;



void *gestionar_hilo_cpu(void *arg)
{
    int cliente_CPU = *(int *)arg;
    enviarHandshake(2, 3, cliente_CPU);
    log_info(logger_memoria, "Conectado CPU - FD: %d", cliente_CPU);
    enviar_configuracion_a_cpu(cliente_CPU);

    while (1)
    {
        t_paquete_CPU *paquete = recibir_paquete_cpu(cliente_CPU);
        if (!paquete)
            break;

        t_operaciones_cpu operacion = paquete->codigo_operacion;

        switch (operacion)
        {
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

    log_warning(logger_memoria, "CPU desconectado (FD=%d)", cliente_CPU);
    close(cliente_CPU);
    return NULL;
}

void *gestionar_hilo_kernel(void *arg)
{
    int cliente_fd = *(int *)arg;

    log_info(logger_memoria, "Kernel conectado (FD=%d)", cliente_fd);

    t_paquete_kernel *paquete = recibir_paquete_kernel(cliente_fd);
    if (!paquete)
    {
        log_warning(logger_memoria, "Error recibiendo paquete del Kernel (fd=%d)", cliente_fd);
        close(cliente_fd);
        return NULL;
    }

    t_operaciones_kernel operacion = paquete->codigo_operacion;

    switch (operacion)
    {
    case CREACION_PROCESO:
        procesar_creacion_proceso(paquete, cliente_fd);
        break;
    case FINALIZACION_PROCESO:
        procesar_finalizacion_proceso(paquete, cliente_fd);
        break;
    case SUSPENCION_PROCESO:
        procesar_suspension_proceso(paquete, cliente_fd);
        break;
    case DES_SUSPENCION_PROCESO:
        procesar_desuspension_proceso(paquete, cliente_fd);
        break;
    case MEMORY_DUMP:
        dump_memoria(paquete, cliente_fd);
        break;
    case CONSULTAR_DISPONIBILIDAD_MEMORIA:
        procesar_disponibilidad_memoria(paquete, cliente_fd);
        break;
    default:
        log_warning(logger_memoria, "Código de operación desconocido: %d", operacion);
        break;
    }

    free(paquete->buffer->stream);
    free(paquete->buffer);
    free(paquete);
    close(cliente_fd); // Conexión efímera
    return NULL;
}

int main()
{
    config_data_memoria = inicializarConfiguracionMemoria();
    
    t_log_level log_level = log_level_from_string(config_data_memoria.LOG_LEVEL);
    logger_memoria = log_create("memoria.log", "memoria", 1, log_level);

    swap_manager = inicializar_swap();

    inicializar_estructuras_memoria();
    memoria_principal = malloc(config_data_memoria.TAM_MEMORIA);

    int cantidad_marcos = config_data_memoria.TAM_MEMORIA / config_data_memoria.TAM_PAGINA;
    marcos_libres = calloc(cantidad_marcos, sizeof(bool)); // Todos los marcos comienzan como libres (false)

    int servidor_memoria = iniciarServidorMemoria(config_data_memoria.PUERTO_ESCUCHA);
    log_info(logger_memoria, "Servidor de Memoria escuchando en puerto %d", config_data_memoria.PUERTO_ESCUCHA);

    pseudocodigo = dictionary_create();
    pthread_mutex_init(&pseudocodigo_mtx, NULL);
    paginas_en_swap = dictionary_create();
    tablas_por_pid = dictionary_create();



    while (1)
    {
        int cliente = esperar_cliente(servidor_memoria, logger_memoria);
        if (cliente < 0)
            continue;

        int recibido = 0;
        if (recv(cliente, &recibido, sizeof(int), MSG_WAITALL) <= 0)
        {
            log_warning(logger_memoria, "Error recibiendo handshake (fd=%d)", cliente);
            close(cliente);
            continue;
        }

        log_info(logger_memoria, "Handshake recibido = %d", recibido);

        if (recibido == 1)
        { // Kernel
            log_info(logger_memoria, "Enviando lo recibido: %d", recibido);
            int envidado = 3;
            send(cliente, &envidado, sizeof(int), 0);

            pthread_t hilo_kernel;
            pthread_create(&hilo_kernel, NULL, gestionar_hilo_kernel, &cliente);
            pthread_detach(hilo_kernel);
            continue;
        }
        else if (recibido == 2)
        { // CPU
            pthread_t hilo_cpu;
            pthread_create(&hilo_cpu, NULL, gestionar_hilo_cpu, &cliente);
            pthread_detach(hilo_cpu);
            continue;
        }
        else
        {
            log_warning(logger_memoria, "Handshake no válido. Cerrando cliente fd=%d", cliente);
            close(cliente);
            continue;
        }
    }

    finalizar_memoria();
    close(servidor_memoria);
    return 0;
}