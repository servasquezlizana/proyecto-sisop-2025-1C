#include <stdio.h>
#include <utils/utilsMemoria.h>
// importo la bibloteca de commons para usar diccionarios(clave-valor)
#include <commons/collections/dictionary.h>
// para usar pthread_mutex
#include <pthread.h>
// Diccionario global que va a guardarinstrucciones por PID
#include <commons/collections/list.h>
#include <commons/string.h> // para usar string_trim_right y string_itoa

t_dictionary* pseudocodigo;
t_log* logger_memoria;
pthread_mutex_t pseudocodigo_mtx;
void* memoria_principal;
config_memoria config_data_memoria;

t_dictionary *pseudocodigos;
t_log *logger_memoria;
pthread_mutex_t pseudocodigos_mtx; // mutex para acceder al diccionario de forma segura

   void cargar_pseudocodigo(int pid, char* path_archivo);
    char* obtener_instruccion(int pid, int pc);
    void prueba_manual();

int main()
{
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

    log_info(logger_memoria, "Servidor CPU %d iniciado en el puerto %d", servidor_memoria_CPU, config_data_memoria.PUERTO_ESCUCHA);
    log_info(logger_memoria, "Servidor Kernel %d iniciado en el puerto %d", servidor_memoria_K, config_data_memoria.PUERTO_ESCUCHA);

    // Inicializo estructura compartida
    pseudocodigos = dictionary_create();          // Diccionario para almacenar el pseudocódigo
    pthread_mutex_init(&pseudocodigos_mtx, NULL); // Mutex para proteger el diccionario

    // Prueba de carga de pseudocódigo
    cargar_pseudocodigo(1, "instrucciones_pid1.txt");
    // dentro del main, después de inicializar logger, etc.
    prueba_manual();


    // Diccionario para almacenar pseudocódigo por PID
    pseudocodigo = dictionary_create();
    //Inicializamos el Semaforo
    pthread_mutex_init(&pseudocodigo_mtx, NULL);

    pthread_t hilo_kernel, hilo_cpu;

    // Pasamos la dirección de servidor_memoria a ambos hilos
    pthread_create(&hilo_cpu, NULL, gestionar_hilo_cpu, (void *)&servidor_memoria_CPU);
    pthread_create(&hilo_kernel, NULL, gestionar_hilo_kernel, (void *)&servidor_memoria_K);

    // Esperamos que ambos hilos terminen
    pthread_join(hilo_cpu, NULL);
    pthread_join(hilo_kernel, NULL);

<<<<<<< HEAD
    // finalizo el modulo
=======
    //finalizo el modulo
>>>>>>> 7c3898c57a617f3c3cc14a60f4fdf10f2b97b09e
    log_destroy(logger_memoria);
    free(memoria_principal);
    close(servidor_memoria_CPU);
    close(servidor_memoria_K);
    fclose(archivo_swap);
    return 0;
}

void *gestionar_hilo_cpu(void *arg)
{
    int servidor_memoria = *(int *)arg;
    int cliente_CPU = esperar_cliente(servidor_memoria, logger_memoria);

    handshake_recibidos(2, cliente_CPU);
  while (1) {
        t_peticion_instruccion peticion;

        // Recibimos la estructura con PID y PC desde CPU
        int bytes_recibidos = recv(cliente_CPU, &peticion, sizeof(t_peticion_instruccion), 0);

        if (bytes_recibidos <= 0) {
            log_warning(logger_memoria, "CPU desconectado");
            break;
        }

        // Obtenemos la instrucción correspondiente
        char* instruccion = obtener_instruccion(peticion.pid, peticion.pc);

        if (instruccion != NULL) {
            // Enviamos la instrucción de vuelta a la CPU
            send(cliente_CPU, instruccion, strlen(instruccion) + 1, 0);  // +1 por el '\0'
        } else {
            char* error_msg = "INSTRUCCION_INVALIDA";
            send(cliente_CPU, error_msg, strlen(error_msg) + 1, 0);
        }
    }

    close(cliente_CPU);
    return NULL;  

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

void *gestionar_hilo_kernel(void *arg)
{
    int servidor_memoria = *(int *)arg;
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
        break;
    
    case DES_SUSPENCION_PROCESO:
        break;
    
    case MEMORY_DUMP:
        break;    
    }
    free(paquete->buffer->stream);
    free(paquete->buffer);
    free(paquete);
    return NULL;
}
<<<<<<< HEAD
void cargar_pseudocodigo(int pid, char *path_archivo)
{
    // Intenta abrir el archivo que contiene las instrucciones del proceso
    FILE *archivo = fopen(path_archivo, "r");
    if (archivo == NULL)
    {
        log_error(logger_memoria, "No se pudo abrir el archivo %s", path_archivo);
        return;
    }

    // Crea una lista vacía para almacenar las instrucciones del pseudocódigo
    t_list *instrucciones = list_create();
    char *linea = NULL;
    size_t len = 0;

    // Lee el archivo línea por línea
    while (getline(&linea, &len, archivo) != -1)
    {
        string_trim_right(&linea);              // Elimina el salto de línea '\n' al final
        list_add(instrucciones, strdup(linea)); // Copia la línea y la agrega a la lista
    }

    // Libera la memoria usada por getline y cierra el archivo
    free(linea);
    fclose(archivo);

    // Guarda la lista de instrucciones en el diccionario global, usando el PID como clave
    pthread_mutex_lock(&pseudocodigos_mtx); // Bloquea el acceso al diccionario
    dictionary_put(pseudocodigos, string_itoa(pid), instrucciones);
    pthread_mutex_unlock(&pseudocodigos_mtx); // Desbloquea el acceso

    // Informa por log que se cargó correctamente
    log_info(logger_memoria, "Pseudocódigo cargado para PID %d", pid);
}

char *obtener_instruccion(int pid, int pc)
{
    char *pid_str = string_itoa(pid); // convertimos el PID a string para usar como clave

    pthread_mutex_lock(&pseudocodigos_mtx); // Bloqueamos el diccionario
    t_list *instrucciones = dictionary_get(pseudocodigos, pid_str);
    pthread_mutex_unlock(&pseudocodigos_mtx); // Lo desbloqueamos rápido después de obtener
    free(pid_str);                            // Ya no lo necesitamos
    if (instrucciones == NULL)
    {
        log_error(logger_memoria, "PID %d no encontrado en el diccionario", pid);
        return NULL;
    }

    if (pc < 0 || pc >= list_size(instrucciones))
    {
        log_error(logger_memoria, "PC %d fuera de rango para PID %d", pc, pid);
        return NULL;
    }
    char *instruccion = list_get(instrucciones, pc); // Obtenemos la instrucción

    // Logueamos el acceso
    log_info(logger_memoria, "PID: %d - Obtener instrucción: %d - Instrucción: %s", pid, pc, instruccion);

    return instruccion; // La devolvemos (¡no hacer free!)
}
// --- al final del archivo memoria.c ---
void prueba_manual() {
    char* instruccion = obtener_instruccion(99, 0);
    printf("Instrucción obtenida: %s\n", instruccion);
}
=======
>>>>>>> 7c3898c57a617f3c3cc14a60f4fdf10f2b97b09e
