#include <stdio.h>
#include <utils/utilsMemoria.h>

t_dictionary* pseudocodigo;
t_log* logger_memoria;
pthread_mutex_t pseudocodigo_mtx;
void* memoria_principal;
config_memoria config_data_memoria;

int main() {
    // Inicializo config, logger y conexiones
    config_data_memoria = inicializarConfiguracionMemoria();

    // genero el archivo logger
    t_log_level log_level = log_level_from_string(config_data_memoria.LOG_LEVEL);
    logger_memoria = log_create("memoria.log", "memoria", 0, log_level);

    inicializar_estructuras_memoria();

    memoria_principal = malloc(config_data_memoria.TAM_MEMORIA);

    //Creo el archivo de swap si no existe
    FILE* archivo_swap = fopen("swapfile.bin", "ab+");
    if (!archivo_swap) {
        log_error(logger_memoria, "No se pudo crear swapfile.bin");
        exit(1);
    }

    log_info(logger_memoria, "swapfile.bin verificado o creado correctamente");

    

    int servidor_memoria_K = iniciarServidorMemoria(config_data_memoria.PUERTO_ESCUCHA);
    int servidor_memoria_CPU = iniciarServidorMemoria(config_data_memoria.PUERTO_ESCUCHA);


    log_info(logger_memoria, "Servidor CPU %d iniciado en el puerto %d",servidor_memoria_CPU ,config_data_memoria.PUERTO_ESCUCHA);
    log_info(logger_memoria, "Servidor Kernel %d iniciado en el puerto %d",servidor_memoria_K ,config_data_memoria.PUERTO_ESCUCHA);


    // Diccionario para almacenar pseudocódigo por PID
    pseudocodigo = dictionary_create();
    //Inicializamos el Semaforo
    pthread_mutex_init(&pseudocodigo_mtx, NULL);

    pthread_t hilo_kernel, hilo_cpu;
    
    // Pasamos la dirección de servidor_memoria a ambos hilos
    pthread_create(&hilo_cpu, NULL, gestionar_hilo_cpu, (void*)&servidor_memoria_CPU);
    pthread_create(&hilo_kernel, NULL, gestionar_hilo_kernel, (void*)&servidor_memoria_K);

    // Esperamos que ambos hilos terminen
    pthread_join(hilo_cpu, NULL);
    pthread_join(hilo_kernel, NULL);

    //finalizo el modulo
    log_destroy(logger_memoria);
    free(memoria_principal);
    close(servidor_memoria_CPU);
    close(servidor_memoria_K);
    fclose(archivo_swap);
    return 0;
}

void* gestionar_hilo_cpu(void* arg){
    int servidor_memoria = *(int*)arg;
    int cliente_CPU = esperar_cliente(servidor_memoria, logger_memoria);
    
    handshake_recibidos(2, cliente_CPU);
    log_info(logger_memoria, "Servidor %d conectado con el CPU %d", servidor_memoria, cliente_CPU);

    while(1){
        //CPU me manda un paquete

        t_paquete_CPU* paquete = recibir_paquete_cpu(cliente_CPU);// recibo los pseudocodigos de Kernel
        int bytes_recibidos = recv(cliente_CPU, &paquete, sizeof(t_paquete_CPU), 0);

        /*Detecto si me llego un mensaje sin errores*/
        if(bytes_recibidos <= 0){
            log_warning(logger_memoria, "CPU desconectado");
            break;
        }

        t_operaciones_cpu operacion = paquete-> codigo_operacion; // guardo el codigo de operacion que me manda CPU

        //entro a switcher los codigos de operacion para saber que es lo que tengo que hacer (las funciones se desarrollan en el Checkpoin 3)
        switch (operacion)
        {
            case P_INSTRUCCION:
                enviar_instruccion(cliente_CPU, paquete, logger_memoria);
            break;

            case ACTUALIZAR_PC:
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

            case MARCO:
                recibir_marco(cliente_CPU, paquete);
            break;

            case ACTUALIZAR_MEM:
                recibir_actualizar_memoria(cliente_CPU, paquete);
            break;

        } 
    
    // finalizo el while eliminado el paquete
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

    handshake_recibidos(1, cliente_kernel);
    log_info(logger_memoria, "Servidor %d conectado con el Kernel %d", servidor_memoria, cliente_kernel);
    log_info(logger_memoria, "## Kernel conectado - FD del socket %d", cliente_kernel);

    t_paquete_kernel* paquete = recibir_paquete_kernel(cliente_kernel);// recibo los pseudocodigos de Kernel
    log_info(logger_memoria, "tenemos paquete");
    t_operaciones_kernel operacion = paquete-> codigo_operacion; // guardo el codigo de operacion

    switch (operacion)
    {
    case CREACION_PROCESO:
        procesar_creacion_proceso(paquete, cliente_kernel); // Esta mockeado, siempre se devuelve 1
        break;

    case FINALIZACION_PROCESO:
        procesar_finalizacion_proceso(paquete, cliente_kernel);
        break;

    case SUSPENCION_PROCESO:
        procesar_suspension_proceso(paquete, cliente_kernel);
        break;
    
    case DES_SUSPENCION_PROCESO:
        procesar_desuspension_proceso(paquete,cliente_kernel);
        break;
    
    case MEMORY_DUMP:
        dump_memoria();
        break;
    }
    free(paquete->buffer->stream);
    free(paquete->buffer);
    free(paquete);
    return NULL;
}
