#include <utils/utilsCPU.h>
#include <utils/utils.h>



#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>
#include <unistd.h>
#include <string.h>

// --- MOCK KERNEL ---

void* mock_kernel_server(void* arg) {
    int fd_servidor_dispatch = iniciar_servidor("127.0.0.1", puerto_escucha_dispatch);
    int fd_servidor_interrupt = iniciar_servidor("127.0.0.1", puerto_escucha_interrupt);

    if (fd_servidor_dispatch == -1 || fd_servidor_interrupt == -1) {
        log_error(logger_cpu, "[Mock Kernel] No se pudieron iniciar los servidores. Abortando prueba.");
        return NULL;
    }
    
    log_info(logger_cpu, "[Mock Kernel] Esperando conexión de CPU en puerto DISPATCH...");
    int fd_cpu_dispatch = esperar_cliente(fd_servidor_dispatch);
    
    log_info(logger_cpu, "[Mock Kernel] Esperando conexión de CPU en puerto INTERRUPT...");
    int fd_cpu_interrupt = esperar_cliente(fd_servidor_interrupt);
    
    log_info(logger_cpu, "[Mock Kernel] CPU conectada en ambos puertos.");

    // --- PRUEBA 1: Enviar un PCB y esperar una syscall ---
    log_info(logger_cpu, "[Mock Kernel] Enviando PCB de prueba (PID=99, PC=0) a la CPU...");
    PID_PC pcb_prueba = { .pid = 99, .pc = 0 };
    
    // Suponiendo que tienes una función para serializar y enviar esto...
    // Si no, debes crearla. Aquí simulo el envío.
    t_paquete* paquete_pcb = malloc(sizeof(t_paquete));
    paquete_pcb->codigo_operacion = PROCESSO;
    paquete_pcb->buffer = malloc(sizeof(t_buffer));
    paquete_pcb->buffer->size = sizeof(int) * 2;
    paquete_pcb->buffer->stream = malloc(paquete_pcb->buffer->size);
    memcpy(paquete_pcb->buffer->stream, &pcb_prueba, paquete_pcb->buffer->size);
    enviar_paquete(paquete_pcb, fd_cpu_dispatch); // Necesitarás una función genérica enviar_paquete

    eliminar_paquete(paquete_pcb);

    // Esperar la syscall de vuelta
    log_info(logger_cpu, "[Mock Kernel] Esperando SYSCALL de la CPU...");
    t_paquete* paquete_recibido = recibir_paquete(fd_cpu_dispatch); // Necesitarás una función genérica recibir_paquete
    
    if (paquete_recibido && paquete_recibido->codigo_operacion == SYSCALL) {
        log_info(logger_cpu, "[Mock Kernel] ¡ÉXITO! Se recibió una SYSCALL de la CPU.");
        // Podrías deserializar y verificar que es "IO DISCO 500"
    } else {
        log_error(logger_cpu, "[Mock Kernel] ERROR: Se esperaba una SYSCALL pero se recibió otro paquete o nada.");
    }
    
    if (paquete_recibido) eliminar_paquete(paquete_recibido);

    liberar_conexion(fd_cpu_dispatch);
    liberar_conexion(fd_cpu_interrupt);
    log_info(logger_cpu, "[Mock Kernel] Prueba finalizada.");
    return NULL;
}

// --- MOCK MEMORIA ---

// Este es el "script" que la memoria mock devolverá
const char* script_proceso_99[] = {
    "WRITE 0 PRUEVA_DE_MEMORIA",    // PC=0
    "WRITE 32 TODOS",               // PC=1
    "WRITE 64 QUEREMOS",
    "WRITE 96 LA_SWITCH_2",
    "WRITE 128 CON_EL_JUEGO",
    "WRITE 160 MARIO_KART",
    "WRITE 192 Y_EL_JUEGO",
    "WRITE 224 POKEMON_LEGENDS",
    "NOOP",
    "NOOP",
    "READ 128 12",
    "WRITE 4 B",
    "NOOP",
    "WRITE 35 A",
    "WRITE 32 TOD@S",
    "READ 224 7",
    "READ 106 1",
    "NOOP",
    "NOOP",
    "READ 96 11",
    "READ 224 15",
    "READ 0 17",
    "NOOP",
    "IO DISCO 999999",
    "NOOP",
    "EXIT" // PC=27 (Esta instrucción es una SYSCALL)
};
const int SCRIPT_LEN = sizeof(script_proceso_99) / sizeof(char*);

void* mock_memoria_server(void* arg) {
    int fd_servidor_memoria = iniciar_servidor("127.0.0.1", puerto_memoria);
    if (fd_servidor_memoria == -1) {
        log_error(logger_cpu, "[Mock Memoria] No se pudo iniciar el servidor. Abortando prueba.");
        return NULL;
    }

    log_info(logger_cpu, "[Mock Memoria] Esperando conexión de CPU...");
    int fd_cpu_memoria = esperar_cliente(fd_servidor_memoria);
    log_info(logger_cpu, "[Mock Memoria] CPU conectada. Esperando peticiones...");
    
    // Simular el handshake inicial y el envío de config de memoria
    // Aquí puedes enviar tam_pags, etc.
    // Esto es crucial para que tu CPU se inicialice correctamente.
    t_paquete* paquete_config = malloc(sizeof(t_paquete));
    paquete_config->codigo_operacion = TAM_PAGS;
    paquete_config->buffer = malloc(sizeof(t_buffer));
    paquete_config->buffer->size = sizeof(int) * 3;
    paquete_config->buffer->stream = malloc(paquete_config->buffer->size);
    int temp_tam_pags = 64;
    int temp_entradas_tabla = 4;
    int temp_niveles = 2;
    memcpy(paquete_config->buffer->stream, &temp_tam_pags, sizeof(int));
    memcpy(paquete_config->buffer->stream + sizeof(int), &temp_entradas_tabla, sizeof(int));
    memcpy(paquete_config->buffer->stream + sizeof(int) * 2, &temp_niveles, sizeof(int));
    enviar_paquete(paquete_config, fd_cpu_memoria);
    eliminar_paquete(paquete_config);


    while(1) {
        t_paquete* paquete_recibido = recibir_paquete(fd_cpu_memoria);
        if (!paquete_recibido) {
            log_info(logger_cpu, "[Mock Memoria] CPU se desconectó.");
            break; // Conexión cerrada
        }

        switch(paquete_recibido->codigo_operacion) {
            case P_INSTRUCCION: {
                PID_PC pcb;
                memcpy(&pcb, paquete_recibido->buffer->stream, sizeof(PID_PC));
                log_info(logger_cpu, "[Mock Memoria] Petición de instrucción para PID %d, PC %d.", pcb.pid, pcb.pc);
                
                if (pcb.pc < SCRIPT_LEN) {
                    const char* instruccion = script_proceso_99[pcb.pc];
                    enviar_paquete_con_string(fd_cpu_memoria, P_INSTRUCCION, instruccion);
                    log_info(logger_cpu, "[Mock Memoria] Enviada instrucción: %s", instruccion);
                } else {
                    log_error(logger_cpu, "[Mock Memoria] PC fuera de rango del script de prueba!");
                }
                break;
            }
            case MARCO: {
                log_info(logger_cpu, "[Mock Memoria] Petición de traducción de marco.");
                const char* marco_falso = "5";
                enviar_paquete_con_string(fd_cpu_memoria, MARCO, marco_falso);
                log_info(logger_cpu, "[Mock Memoria] Enviado marco de prueba: %s", marco_falso);
                break;
            }
            case PAG_COMPLETA: {
                log_info(logger_cpu, "[Mock Memoria] Petición de página completa.");
                char pagina_falsa[64]; // Usar tam_pags real
                memset(pagina_falsa, 'X', 64);
                enviar_paquete_con_bytes(fd_cpu_memoria, PAG_COMPLETA, pagina_falsa, 64);
                log_info(logger_cpu, "[Mock Memoria] Enviada página de prueba (llena de 'X').");
                break;
            }
            // Añade más casos según necesites (W_MEM, R_MEM, etc.)
            default:
                log_warning(logger_cpu, "[Mock Memoria] Recibido opcode desconocido: %d", paquete_recibido->codigo_operacion);
        }
        eliminar_paquete(paquete_recibido);
    }
    liberar_conexion(fd_cpu_memoria);
    return NULL;
}


// --- MAIN DE PRUEBA ---

int main(int argc, char* argv[]) {
    // Es MUY importante que tu lógica de CPU no use el `argv[1]`
    // en la prueba, ya que no se lo pasaremos. O se lo pasas hardcodeado.
    identificador = "CPU_TEST"; 

    // Usar una función que lea "tests/cpu_test.config" o hardcodear los valores
    iniciar_parametros_globales(); // Asegúrate que esta función lea el .config correcto
    
    // Crear estructuras de caché y tlb
    crear_estructuras_tlb_cache();
    
    // Lanzar mocks
    pthread_t hilo_mock_kernel, hilo_mock_memoria;
    pthread_create(&hilo_mock_kernel, NULL, mock_kernel_server, NULL);
    pthread_create(&hilo_mock_memoria, NULL, mock_memoria_server, NULL);
    
    sleep(1); // Pequeña pausa para que los servidores levanten

    // Iniciar la lógica de la CPU a probar
    log_info(logger_cpu, "[Test Main] Conectando CPU a los Mocks...");
    iniciar_conexion_modulos();

    log_info(logger_cpu, "[Test Main] Iniciando Ciclo de Ejecución de la CPU...");
    cicloDeEjecucion();

    log_info(logger_cpu, "[Test Main] La prueba ha finalizado. Esperando a que los hilos terminen.");
    
    // Detener los hilos de los servidores mock
    pthread_cancel(hilo_mock_kernel);
    pthread_cancel(hilo_mock_memoria);
    
    pthread_join(hilo_mock_kernel, NULL);
    pthread_join(hilo_mock_memoria, NULL);

    terminar_programa();
    return 0;
}

// NOTA: Necesitarás crear funciones helper como `enviar_paquete_con_string`
// o `recibir_paquete` si no las tienes en tus utils. Son envoltorios
// sobre tu lógica de serialización para hacer el código de prueba más limpio.














/*

int main(int argc, char* argv[]){
    //identificador = argv[1];
    identificador = "1";
    iniciar_parametros_globales(identificador);
    iniciar_conexion_modulos();
    crear_estructuras_tlb_cache();
    pthread_t hilo_cicloDeEjecucion;
	pthread_create(&hilo_cicloDeEjecucion, NULL, (void*)cicloDeEjecucion, NULL);
    pthread_join(hilo_cicloDeEjecucion, NULL);
    terminar_programa();
    return EXIT_SUCCESS;
}

*/

/* PARAMETROS */
void iniciar_parametros_globales(char* identificador)
{
    char* archivo_config_cpu = string_new();

    string_append(&archivo_config_cpu, "./cpu");
    string_append(&archivo_config_cpu, identificador);
    string_append(&archivo_config_cpu, ".config");

    config_cpu = config_create(archivo_config_cpu);

    ip_memoria = config_get_string_value(config_cpu,"IP_MEMORIA");
    puerto_memoria = config_get_string_value(config_cpu,"PUERTO_MEMORIA");
    ip_kernel = config_get_string_value(config_cpu,"IP_KERNEL");
    puerto_escucha_dispatch = config_get_string_value(config_cpu,"PUERTO_KERNEL_DISPATCH");
    puerto_escucha_interrupt = config_get_string_value(config_cpu,"PUERTO_KERNEL_INTERRUPT");
    entradas_tlb = config_get_int_value(config_cpu,"ENTRADAS_TLB");
    reemplazo_tlb = config_get_string_value(config_cpu,"REEMPLAZO_TLB");
    entradas_cache = config_get_int_value(config_cpu,"ENTRADAS_CACHE");
    reemplazo_cache = config_get_string_value(config_cpu,"REEMPLAZO_CACHE");
    retardo_cache = config_get_int_value(config_cpu,"RETARDO_CACHE");

    log_level = config_get_string_value(config_cpu,"LOG_LEVEL");

    tlb_habilitada = entradas_tlb;
    cache_habilitada = entradas_cache;

    char* archivo_logger_obligatorio = string_new();
    string_append(&archivo_logger_obligatorio, "cpu");
    string_append(&archivo_logger_obligatorio, identificador);
    string_append(&archivo_logger_obligatorio, "_log_obligatorio.log");

    char* nombre_cpu = string_new();
    string_append(&nombre_cpu, "cpu");
    string_append(&nombre_cpu, identificador);

    char* nombre_cpu_dup = string_duplicate(nombre_cpu);
    string_append(&nombre_cpu, "_logs.log");

    logger_cpu = log_create(nombre_cpu, nombre_cpu_dup, 1, LOG_LEVEL_INFO);
    logger_obligatorio_cpu = log_create(archivo_logger_obligatorio, nombre_cpu, 1, LOG_LEVEL_INFO);

    free(archivo_logger_obligatorio);
    free(nombre_cpu);
    free(nombre_cpu_dup);
    free(archivo_config_cpu);
}

/* COMUNICACIONES */
void iniciar_conexion_modulos()
{
    pthread_t hilo_dispatch, hilo_interrupt, hilo_memoria;
    
	pthread_create(&hilo_dispatch, NULL, (void*)canal_dispatch, NULL);
    pthread_create(&hilo_interrupt, NULL, (void*)canal_interrupt, NULL);
	pthread_create(&hilo_memoria, NULL, (void*)canal_memoria, NULL);
	
    pthread_join(hilo_interrupt, NULL);
    pthread_join(hilo_dispatch, NULL);
    pthread_join(hilo_memoria, NULL);
}

void canal_dispatch()
{
    fd_conexion_server_dispatch = crear_conexion(ip_kernel, puerto_escucha_dispatch, logger_cpu, "CANAL DISPATCH");
    enviarHandshake(1, 2, fd_conexion_server_dispatch);
    //enviarPaqueteKernel(fd_conexion_server_dispatch, NEW_CPU, identificador);
    enviarPaqueteKernel(fd_conexion_server_dispatch, NEW_CPU, "cpu bien piola");
    //faltaria el OK
}

void canal_interrupt()
{
    fd_conexion_server_interrupt = crear_conexion(ip_kernel, puerto_escucha_interrupt, logger_cpu, "CANAL INTERRUPT");
    enviarHandshake(1, 5, fd_conexion_server_interrupt);
    //enviarPaqueteKernel(fd_conexion_server_interrupt, NEW_CPU, identificador);
    enviarPaqueteKernel(fd_conexion_server_interrupt, NEW_CPU, "cpu bien piola");
    //faltaria el ok

}

void canal_memoria()
{   
    fd_conexion_server_memoria = crear_conexion(ip_memoria, puerto_memoria, logger_cpu, "CANAL MEMORIA");
    enviarHandshake(3, 2, fd_conexion_server_memoria);
    void* aux = (void*)recibirPaqueteMemoria(fd_conexion_server_memoria);
    free(aux);
}

/* CREACION DE TLB Y CACHE */

void crear_estructuras_tlb_cache()
{
    if(tlb_habilitada) {
        TransLookasideBuffer = list_create(); /* TLB */
    }

    if(cache_habilitada) {
        // Creamos el array de entradas de caché
        cache_memoria = malloc(sizeof(cache_entry) * entradas_cache);
        
        // Inicializamos todas las entradas como vacías
        for (int i = 0; i < entradas_cache; i++) {
            cache_memoria[i].pagina = -1; // -1 indica que la entrada está libre
            cache_memoria[i].marco = -1;
            cache_memoria[i].R = 0;
            cache_memoria[i].M = 0;
            cache_memoria[i].contenido = NULL;
        }

        puntero_clock = 0;
        cache_entradas_ocupadas = 0;
        log_info(logger_cpu, "Caché de %d entradas creada.", entradas_cache);
    }
}


/* CICLO DE EJECUCION */
void cicloDeEjecucion()
{
    while(1)
    {
        log_info(logger_cpu, "Esperando PCB del Kernel...");
        pid_pc = NULL;
        pid_pc = (PID_PC*)recibirPaqueteKernel(fd_conexion_server_dispatch);
        if (pid_pc == NULL) {
            log_error(logger_cpu, "Se cerró la conexión con Kernel o hubo un error. Terminando CPU.");
            break; // Salir del bucle si el Kernel se desconecta
        }
        log_info(logger_cpu, "## %s ## PID: %d - Llego del kernel", identificador, pid_pc->pid);
        ciclo = 1;
        while (ciclo) {    
            log_info(logger_obligatorio_cpu, "## %s ## PID: %d - FETCH - Program Counter: %d", identificador, pid_pc->pid, pid_pc->pc);
            enviarPaqueteMemoria(fd_conexion_server_memoria, P_INSTRUCCION, pid_pc, NULL, NULL);
            char* cmdLine = (char*)recibirPaqueteMemoria(fd_conexion_server_memoria);
            decodeExecute(cmdLine);
            chequeoInterrupcion(pid_pc->pid);
            free(cmdLine);
        }
        free(pid_pc);
        limpiar_cache_por_desalojo();
    }
    return;
}

void decodeExecute(char* cmdLine)
{
    char** cmd = string_split(cmdLine, " ");
    instruction_code instr_code = getInstructionCode(cmd[0]);
   
    switch(instr_code) {
        case NOOP:
            log_info(logger_obligatorio_cpu, "## %s ## PID: %d - Ejecutando: %s", identificador, pid_pc->pid, cmd[0]);
            pid_pc->pc++;
            break;
        case WRITE:
            ejecutar_operacion_write_read(cmd[1], cmd[2], NULL, WRITE);
            log_info(logger_obligatorio_cpu, "## %s ## PID: %d - Ejecutando: %s - %s %s", identificador, pid_pc->pid, cmd[0], cmd[1], cmd[2]);
            pid_pc->pc++;
            break;
        case READ:
            ejecutar_operacion_write_read(cmd[1], NULL, cmd[2], READ);
            log_info(logger_obligatorio_cpu, "## %s ## PID: %d - Ejecutando: %s - %s %s", identificador, pid_pc->pid, cmd[0], cmd[1], cmd[2]);
            pid_pc->pc++;
            break;
        case GOTO:
            log_info(logger_obligatorio_cpu, "## %s ## PID: %d - Ejecutando: %s - %s", identificador, pid_pc->pid, cmd[0], cmd[1]);
            pid_pc->pc = strtoul(cmd[1], NULL, 10);
            break;
        default:
            log_info(logger_obligatorio_cpu, "## %s ## PID: %d - Ejecutando: %s - %s", identificador, pid_pc->pid, cmd[0], cmd[1]);
            enviarPaqueteKernel(fd_conexion_server_dispatch, SYSCALL, cmdLine);
            ciclo = 0;
            if(instr_code != EXIT) pid_pc->pc++;
            break;
    }
    string_array_destroy(cmd);
    return;
}

void ejecutar_operacion_write_read(char* direccion_logica, char* datos, char* tamanio, int caso)
{
    /* ETAPA 1: OBTENER DIRECCIÓN FÍSICA (TRADUCCIÓN) */
    int direccion_logica_int = atoi(direccion_logica);

    // Calcular nro_pagina y desplazamiento a partir de la dirección lógica.
    int indice = -1, nro_pagina = -1, desplazamiento = -1, nro_marco = -1;
    
    nro_pagina = (int)floor(direccion_logica_int / tam_pags);
    desplazamiento = (int)floor(direccion_logica_int % tam_pags);

    tlb* entrada_tlb = NULL;
    char* direccion_logica_char = string_new();

    for (size_t X = 1; X <= cant_niveles; X++)
    {   
        int potencia = (int)pow(cant_entradas_tabla, (cant_niveles - X));
        indice = (int)floor(nro_pagina / potencia);
        string_append(&direccion_logica_char, string_itoa(indice % cant_entradas_tabla));
        string_append(&direccion_logica_char, "/");
        indice = 0;
    }
    
    char* desplazamiento_char = string_itoa(desplazamiento);
    string_append(&direccion_logica_char, string_itoa(desplazamiento));
    free(desplazamiento_char);

    char* marco_str = string_new();

    /* Translation Lookside Buffer */
    if (tlb_habilitada) {
        tlb* entrada_en_tlb = _find_marco_by_page(TransLookasideBuffer, nro_pagina);
        if (entrada_en_tlb != NULL) // TLB HIT
        {
            log_info(logger_obligatorio_cpu, "PID: %d - TLB HIT - Pagina: %d", pid_pc->pid, nro_pagina);
            marco_str = string_duplicate(entrada_tlb->marco);
            if (!strcmp(reemplazo_tlb, "LRU")) {
                bool _has_page(void* ptr) {
                    tlb* entry = (tlb*) ptr;
                    return (entry->pag == nro_pagina);
                }
                tlb* elemento_removido = list_remove_by_condition(TransLookasideBuffer, _has_page);
                list_add(TransLookasideBuffer, elemento_removido);
            }
        }else { // TLB MISS
            log_info(logger_obligatorio_cpu, "PID: %d - TLB MISS - Pagina: %d", pid_pc->pid, nro_pagina);
            enviarPaqueteMemoria(fd_conexion_server_memoria, MARCO, direccion_logica_char, NULL, NULL);
            marco_str = (char*)recibirPaqueteMemoria(fd_conexion_server_memoria);
            
            //Actualizar TLB    
            tlb_w(nro_pagina, string_duplicate(marco_str));
        }
        nro_marco = atoi(marco_str); // Tengo el número de marco físico
        log_info(logger_obligatorio_cpu, "PID: %d - OBTENER MARCO - Página: %d - Marco: %d", pid_pc->pid, nro_pagina, nro_marco);
    }else{
            enviarPaqueteMemoria(fd_conexion_server_memoria, MARCO, &(pid_pc->pid), direccion_logica_char, NULL);
            marco_str = (char*)recibirPaqueteMemoria(fd_conexion_server_memoria);
            nro_marco = atoi(marco_str); // Tengo el número de marco físico
            log_info(logger_obligatorio_cpu, "PID: %d - OBTENER MARCO - Página: %d - Marco: %d", pid_pc->pid, nro_pagina, nro_marco);
    }
    
    // ETAPA 2: ACCEDER A LOS DATOS

    char* df_log = armar_df_string(nro_marco, desplazamiento);

    /* Cache */
    if(cache_habilitada){ //CACHE HABILITADA
        int indice_cache = find_pagina_in_cache(nro_pagina);

        if (indice_cache != -1)
        { // CACHE HIT
            log_info(logger_obligatorio_cpu, "PID: %d - Cache ADD - Pagina: %d", pid_pc->pid, nro_pagina);
            // La página ya está en caché, la actualizamos.
            char* contenido_actual = cache_memoria[indice_cache].contenido;

            if(caso == READ){
                char* contenido_leido = string_substring(contenido_actual, desplazamiento, atoi(tamanio));
                printf("%s\n", contenido_leido);
                log_info(logger_obligatorio_cpu, "## %s ## PID: %d - Acción: Lectura - Dirección Física: %s - Valor: %s", identificador, pid_pc->pid, df_log, contenido_leido);
                free(contenido_leido);
            }else if(caso == WRITE){
                log_info(logger_obligatorio_cpu, "## %s ## PID: %d - Acción: ESCRITURA - Dirección Física: %s - Valor: %s", identificador, pid_pc->pid, df_log, datos);

                // Aquí debes modificar el contenido en el desplazamiento correcto
                memcpy(contenido_actual + desplazamiento, datos, strlen(datos));
                cache_memoria[indice_cache].M = 1; // Fue modificada
            }

            cache_memoria[indice_cache].R = 1; // Fue referenciada

        } else { // CACHE MISS
            log_info(logger_obligatorio_cpu, "PID: %d - Cache Miss - Pagina: %d", pid_pc->pid, nro_pagina);

            // 1. Pedir la página completa a memoria
            enviarPaqueteMemoria(fd_conexion_server_memoria, PAG_COMPLETA, &(pid_pc->pid), &nro_marco, NULL);
            char* pagina_completa = (char*)recibirPaqueteMemoria(fd_conexion_server_memoria);

            if(caso == READ){
                char* contenido_leido = string_substring(pagina_completa, desplazamiento, atoi(tamanio));
                printf("%s\n", contenido_leido);
                log_info(logger_obligatorio_cpu, "## %s ## PID: %d - Acción: Lectura - Dirección Física: %s - Valor: %s", identificador, pid_pc->pid, df_log, contenido_leido);
                free(contenido_leido);
            }else if(caso == WRITE){
                log_info(logger_obligatorio_cpu, "## %s ## PID: %d - Acción: ESCRITURA - Dirección Física: %s - Valor: %s", identificador, pid_pc->pid, df_log, datos);

                // Aquí modificamos el contenido de la pagina en el desplazamiento correcto
                memcpy(pagina_completa + desplazamiento, datos, strlen(datos));
            }

            // 3. Encontrar un lugar en la caché para guardarla
            int indice_destino = -1;
            if (cache_entradas_ocupadas < entradas_cache) {
                // Hay espacio libre
                indice_destino = cache_entradas_ocupadas;
                cache_entradas_ocupadas++;
            } else {
                // No hay espacio, hay que reemplazar
                if (strcmp(reemplazo_cache, "CLOCK") == 0) {
                    indice_destino = find_victim_clock();
                } else { // CLOCK-M
                    indice_destino = find_victim_clock_m();
                }
                // Antes de sobreescribir, verificar si la víctima está sucia
                escribir_pagina_sucia_a_memoria(indice_destino);
                free(cache_memoria[indice_destino].contenido); // Liberar contenido viejo
            }

            // 4. Guardar la nueva página en la caché
            log_info(logger_obligatorio_cpu, "PID: %d - Cache Add - Pagina: %d", pid_pc->pid, nro_pagina);
            cache_memoria[indice_destino].pagina = nro_pagina;
            cache_memoria[indice_destino].marco = nro_marco;
            cache_memoria[indice_destino].contenido = pagina_completa;
            cache_memoria[indice_destino].R = 1; // Recién cargada y referenciada

            if (caso == WRITE) {
                cache_memoria[indice_destino].M = 1;
            } else { // caso READ
                cache_memoria[indice_destino].M = 0; // Se cargó por una lectura, no está modificada.
            }

        }
    }else{ //CACHE DESHABILITADA
        if(caso == READ){
            enviarPaqueteMemoria(fd_conexion_server_memoria, R_MEM, &(pid_pc->pid),df_log, tamanio);
            char* pagina_leida = (char*)recibirPaqueteMemoria(fd_conexion_server_memoria);
            printf("%s\n", pagina_leida);
            log_info(logger_obligatorio_cpu, "## %s ## PID: %d - Acción: Lectura - Dirección Física: %s - Valor: %s", identificador, pid_pc->pid, df_log, pagina_leida);
            free(pagina_leida);
        }else if(caso == WRITE){
            log_info(logger_obligatorio_cpu, "## %s ## PID: %d - Acción: ESCRITURA - Dirección Física: %s - Valor: %s", identificador, pid_pc->pid, df_log, datos);
            enviarPaqueteMemoria(fd_conexion_server_memoria, W_MEM, &(pid_pc->pid), df_log, datos);
            recibirOKMemoria(fd_conexion_server_memoria);

        }
    }

free(df_log);
free(marco_str);
free(direccion_logica_char);
return;
}

void tlb_w(int pagina, char* marco)
{
    tlb* entrada_tlb = malloc(sizeof(tlb));
    entrada_tlb->pag = pagina;
    entrada_tlb->marco = marco;
    if(list_size(TransLookasideBuffer) >= entradas_tlb) list_remove(TransLookasideBuffer, 0);    
    list_add(TransLookasideBuffer, entrada_tlb);
    return;
}

// Escribe una página sucia de la caché a la memoria principal.
static void escribir_pagina_sucia_a_memoria(int indice_victima)
{
    if (cache_memoria[indice_victima].M == 1) {
        log_info(logger_obligatorio_cpu, "PID: %d - Memory Update - Página: %d - Frame: %d", pid_pc->pid, cache_memoria[indice_victima].pagina, cache_memoria[indice_victima].marco);
        
        // Aquí asumimos que tienes un opcode ACTUALIZAR_PAG_COMPLETA que espera PID, marco y contenido.
        enviarPaqueteMemoria(fd_conexion_server_memoria, ACTUALIZAR_MEM, &(pid_pc->pid), &(cache_memoria[indice_victima].marco), cache_memoria[indice_victima].contenido);
        recibirOKMemoria(fd_conexion_server_memoria); // Esperar confirmación
    }
return;
}

// Encuentra una víctima usando el algoritmo CLOCK.
static int find_victim_clock()
{
    while(1) { // El puntero dará vueltas hasta encontrar una víctima
        if (cache_memoria[puntero_clock].R == 0) {
            // Víctima encontrada
            int indice_victima = puntero_clock;
            puntero_clock = (puntero_clock + 1) % entradas_cache; // Avanzar puntero para la próxima vez
            return indice_victima;
        } else {
            // Dar una segunda oportunidad
            cache_memoria[puntero_clock].R = 0;
            puntero_clock = (puntero_clock + 1) % entradas_cache; // Avanzar puntero
        }
    }
}

// Encuentra una víctima usando el algoritmo CLOCK-M.
static int find_victim_clock_m() {
    // Primera vuelta: buscando (R=0, M=0)
    for (int i = 0; i < entradas_cache; i++) {
        if (cache_memoria[puntero_clock].R == 0 && cache_memoria[puntero_clock].M == 0) {
            int indice_victima = puntero_clock;
            puntero_clock = (puntero_clock + 1) % entradas_cache;
            return indice_victima;
        }
        puntero_clock = (puntero_clock + 1) % entradas_cache;
    }

    // Segunda vuelta: buscando (R=0, M=1) y poniendo R=0
    while(1) {
        if (cache_memoria[puntero_clock].R == 0 && cache_memoria[puntero_clock].M == 1) {
             int indice_victima = puntero_clock;
            puntero_clock = (puntero_clock + 1) % entradas_cache;
            return indice_victima;
        }
        cache_memoria[puntero_clock].R = 0;
        puntero_clock = (puntero_clock + 1) % entradas_cache;
    }
}

// Escribe todas las páginas sucias a memoria. Útil al desalojar un proceso o terminar.
void flush_cache_a_memoria() {
    if(!cache_habilitada) return;
    
    log_info(logger_cpu, "Haciendo flush de la caché a memoria...");
    for(int i = 0; i < entradas_cache; i++) {
        if(cache_memoria[i].pagina != -1) { // Si la entrada está en uso
            escribir_pagina_sucia_a_memoria(i);
        }
    }
}

// Debes llamar a flush_cache_a_memoria() y luego limpiar la caché
// cuando un proceso es desalojado. Podrías crear una función para eso.
void limpiar_cache_por_desalojo() {
    if (!cache_habilitada) return;

    flush_cache_a_memoria();

    // Marcar todas las entradas como libres
    for (int i = 0; i < entradas_cache; i++) {
        if (cache_memoria[i].contenido != NULL) {
            free(cache_memoria[i].contenido);
        }
        cache_memoria[i].pagina = -1;
        cache_memoria[i].marco = -1;
        cache_memoria[i].R = 0;
        cache_memoria[i].M = 0;
        cache_memoria[i].contenido = NULL;
    }
    puntero_clock = 0;
    cache_entradas_ocupadas = 0;
    log_info(logger_cpu, "Caché limpiada por desalojo de proceso.");
}

/*SENDS*/
void enviarHandshake_CPU(int respuestaEsperada, int fd_conexion)
{
    int handshake = 2;
    send(fd_conexion, &handshake, sizeof(int), 0);
    int respuesta = 0;
    recv(fd_conexion, &respuesta, sizeof(int),MSG_WAITALL);
    if (respuesta != respuestaEsperada) {
        perror("Error en el Handshake \n");
        return;
    }
    printf("Hanshake finalizado \n");
}

void enviarPaqueteMemoria(int fd_conexion, int instruccion, void* valoresAEnviar, void* masValores, void* yMasValores)
{
    t_buffer* buffer = malloc(sizeof(t_buffer));
    int desplazamiento = 0;
    
    switch (instruccion)
    {
    case P_INSTRUCCION:
        PID_PC* valores = (PID_PC*)valoresAEnviar;
        buffer->size = 2 * sizeof(uint32_t);
        buffer->stream = malloc(buffer->size);
        memcpy(buffer->stream + desplazamiento, &(valores->pid), sizeof(int));
        desplazamiento += sizeof(int);
        memcpy(buffer->stream + desplazamiento, &(valores->pc), sizeof(int));
        break;

    case W_MEM:
    case R_MEM: //ACA ENVIO PID(int), DIRECCION FISICA(char), tamanio o datos (la logica es la misma si envio char* por eso los uni) 
        int* pid_p = (int*)valoresAEnviar;
        char* direccion_fisica = (char*)masValores;
        int direccion_fisica_length = strlen(direccion_fisica);
        char* tamanio_datos = (char*) yMasValores;
        int tamanio_datos_length = strlen(tamanio_datos);
        buffer->size = 3 * sizeof(uint32_t) + direccion_fisica_length + tamanio_datos_length;
        buffer->stream = malloc(buffer->size);
        memcpy(buffer->stream + desplazamiento, pid_p, sizeof(uint32_t));
        desplazamiento += sizeof(uint32_t);
        memcpy(buffer->stream + desplazamiento, &direccion_fisica_length, sizeof(uint32_t));
        desplazamiento += sizeof(uint32_t);
        memcpy(buffer->stream + desplazamiento, direccion_fisica, direccion_fisica_length);
        desplazamiento += direccion_fisica_length;
        memcpy(buffer->stream + desplazamiento, &tamanio_datos_length, sizeof(uint32_t));
        desplazamiento += sizeof(uint32_t);
        memcpy(buffer->stream + desplazamiento, tamanio_datos, tamanio_datos_length);
        free(direccion_fisica);
        free(tamanio_datos);
        break;   

    case PAG_COMPLETA: //ACA ENVIO EL PID Y EL MARCO NUMERICOS
        int* pid_p1 = (int*)valoresAEnviar;
        int* marco_p = (int*)masValores;
        buffer->size = 2 * sizeof(uint32_t);
        buffer->stream = malloc(buffer->size);
        memcpy(buffer->stream + desplazamiento, pid_p1, sizeof(uint32_t));
        desplazamiento += sizeof(uint32_t);
        memcpy(buffer->stream + desplazamiento, marco_p, sizeof(uint32_t));
        break;

    case MARCO: // ACA ENVIO EL PID (INT) Y LA DIRECCION LOGICA (CHAR*)
        int* pid_p2 = (int*)valoresAEnviar;
        char* direccion_logica = (char*)masValores;
        int direccion_logica_length = strlen(direccion_logica);
        buffer->size = 2 * sizeof(uint32_t) + direccion_logica_length;
        buffer->stream = malloc(buffer->size);
        memcpy(buffer->stream + desplazamiento, pid_p2, sizeof(uint32_t));
        desplazamiento += sizeof(uint32_t);
        memcpy(buffer->stream + desplazamiento, &direccion_logica_length, sizeof(uint32_t));
        desplazamiento += sizeof(uint32_t);
        memcpy(buffer->stream + desplazamiento, direccion_logica, direccion_logica_length);
        desplazamiento += direccion_logica_length;
        free(direccion_logica);
        break;

    case ACTUALIZAR_MEM: //ACA ENVIO PID, MARCO Y EL CONTENIDO DE UNA PAGINA COMPLETA
        int* pid = (int*) valoresAEnviar;
        int* marco = (int*) masValores;
        char* contenido = (char*) yMasValores;
        int contenido_length = tam_pags;
        buffer->size = 3 * sizeof(uint32_t) + contenido_length;
        buffer->stream = malloc(buffer->size);
        memcpy(buffer->stream + desplazamiento, pid, sizeof(uint32_t));
        desplazamiento += sizeof(uint32_t);
        memcpy(buffer->stream + desplazamiento, marco, sizeof(uint32_t));
        desplazamiento += sizeof(uint32_t);
        memcpy(buffer->stream + desplazamiento, &contenido_length, sizeof(uint32_t));
        desplazamiento += sizeof(uint32_t);
        memcpy(buffer->stream + desplazamiento, contenido, contenido_length);
        break;
    }

    // Creo Paquete para enviar
    t_paquete* paquete = malloc(sizeof(t_paquete));

    paquete->codigo_operacion = instruccion;
    paquete->buffer = buffer;
    
    //Crear el stream final para enviar el socket
    void* streamAEnviar = malloc(paquete->buffer->size + sizeof(int) + sizeof(int));
    desplazamiento = 0;
    memcpy (streamAEnviar + desplazamiento, &(paquete->codigo_operacion), sizeof(int)); // el op code
    desplazamiento += sizeof(int);
    memcpy (streamAEnviar + desplazamiento, &(paquete->buffer->size), sizeof(int)); //size
    desplazamiento += sizeof(uint32_t);
    memcpy (streamAEnviar + desplazamiento, paquete->buffer->stream, paquete->buffer->size); //buffer

    send(fd_conexion, streamAEnviar, (sizeof(int) + paquete->buffer->size + sizeof(int)), 0);

    free(streamAEnviar);
    free(paquete->buffer->stream);
    free(paquete->buffer);
    free(paquete);
    //free(buffer->stream);
    //free(buffer);
}

void enviarPaqueteKernel(int fd_conexion, int instruccion, void* valoresAEnviar)
{
    t_buffer* buffer = malloc(sizeof(t_buffer));
    uint32_t desplazamiento = 0;

    switch (instruccion)
    {
        case SYSCALL:
            char* cmdLine = (char*)valoresAEnviar;
            buffer->size = sizeof(uint32_t) + strlen(cmdLine);
            buffer->stream = malloc(buffer->size);
            int cmdLine_length = strlen(cmdLine);
            memcpy(buffer->stream + desplazamiento, &cmdLine_length, sizeof(uint32_t));
            desplazamiento += sizeof(uint32_t);
            memcpy(buffer->stream + desplazamiento, cmdLine, strlen(cmdLine));   
            break;
        case INTERRUPCION:
            PID_PC* valores = (PID_PC*)valoresAEnviar;
            buffer->size = 2 * sizeof(int);
            buffer->stream = malloc(buffer->size);
            memcpy(buffer->stream + desplazamiento, &(valores->pid), sizeof(int));
            desplazamiento += sizeof(int);
            memcpy(buffer->stream + desplazamiento, &(valores->pc), sizeof(int));
            break;
        case NEW_CPU:
            char* cpu_id = (char*)valoresAEnviar;
            int cpu_id_length = strlen(cpu_id);
            buffer->size = sizeof(uint32_t) + cpu_id_length;
            buffer->stream = malloc(buffer->size);
            memcpy(buffer->stream + desplazamiento, &cpu_id_length, sizeof(uint32_t));
            desplazamiento += sizeof(uint32_t);
            memcpy(buffer->stream + desplazamiento, cpu_id, cpu_id_length);
            break;
    }
    
    // Creo Paquete para enviar
    t_paquete* paquete = malloc(sizeof(t_paquete));
    paquete->codigo_operacion = instruccion;
    paquete->buffer = buffer;

    // Crear el stream final para enviar el socket
    void* streamAEnviar = malloc(buffer->size + sizeof(int) + sizeof(uint32_t));
    desplazamiento = 0;
    memcpy (streamAEnviar + desplazamiento, &(paquete->codigo_operacion), sizeof(int)); // op code
    desplazamiento += sizeof(int);
    memcpy (streamAEnviar + desplazamiento, &(paquete->buffer->size), sizeof(uint32_t)); //size
    desplazamiento += sizeof(uint32_t);
    memcpy (streamAEnviar + desplazamiento, paquete->buffer->stream, paquete->buffer->size); // buffer

    send(fd_conexion, streamAEnviar, (sizeof(int) + paquete->buffer->size + sizeof(uint32_t)), 0);

    free(streamAEnviar);
    free(paquete->buffer->stream);
    free(paquete->buffer);
    free(paquete);
}

/*RCVS*/
void* recibirPaqueteKernel(int unSocket)
{   
    t_paquete* valoresSerializados = malloc(sizeof(t_paquete));
    valoresSerializados->buffer = malloc(sizeof(t_buffer));
        
    // Recibimos el codigo de operacion
    int bytesRecibidos = recv(unSocket, &(valoresSerializados->codigo_operacion), sizeof(int), MSG_WAITALL);
    if (bytesRecibidos <= 0)
    {
        // El otro lado cerró la conexión o hubo un error
        log_info(logger_cpu,"La conexión fue cerrada por kernel o hubo un error.");
        free(valoresSerializados->buffer);
        free(valoresSerializados);
        return NULL;
    }

    // Recibir el tamaño del buffer
    if (recv(unSocket, &(valoresSerializados->buffer->size), sizeof(uint32_t), MSG_WAITALL) <= 0) {
        log_error(logger_cpu, "Error al recibir tamaño del buffer size");
        free(valoresSerializados->buffer);
        free(valoresSerializados);
        return NULL;
    }

    valoresSerializados->buffer->stream = malloc(valoresSerializados->buffer->size);

    if (recv(unSocket, valoresSerializados->buffer->stream, valoresSerializados->buffer->size, MSG_WAITALL) <= 0) {
        log_error(logger_cpu, "Error al recibir el contenido del buffer stream");
        free(valoresSerializados->buffer);
        free(valoresSerializados);
        return NULL;
    }
    
    void* streamAux = valoresSerializados->buffer->stream;
    void* valores = NULL;
    
    switch (valoresSerializados->codigo_operacion)
    {
    case PROCESSO:
        PID_PC* proceso = malloc(sizeof(PID_PC));
        memcpy(&proceso->pid, streamAux, sizeof(int));
        streamAux += sizeof(int);
        memcpy(&proceso->pc, streamAux, sizeof(int));
        valores = malloc(sizeof(PID_PC));
        memcpy(valores, proceso, sizeof(PID_PC));
        free(proceso);
        break;
    case INTERRUPCION:
        int* pid = malloc(sizeof(int));
        memcpy(pid, streamAux, sizeof(int));
        valores = pid;
        free(pid);
        break;  
    default:
        perror("OPCODE INVALIDO");
        break;
    }

    free(valoresSerializados->buffer->stream);
    free(valoresSerializados->buffer);
    free(valoresSerializados);

    return valores;
}

void* recibirPaqueteMemoria(int unSocket)
{   
    t_paquete* valoresSerializados = malloc(sizeof(t_paquete));
    valoresSerializados->buffer = malloc(sizeof(t_buffer));
        
    // Primero recibimos el codigo de operacion
    int bytesRecibidos = recv(unSocket, &(valoresSerializados->codigo_operacion), sizeof(int), MSG_WAITALL);
    if (bytesRecibidos <= 0)
    {
        // El otro lado cerró la conexión o hubo un error
        log_info(logger_cpu,"La conexión fue cerrada por memoria o hubo un error.");
        free(valoresSerializados->buffer);
        free(valoresSerializados);
        return NULL;
    }

    if (recv(unSocket, &(valoresSerializados->buffer->size), sizeof(uint32_t), MSG_WAITALL) <= 0) {
        log_error(logger_cpu, "Error al recibir tamaño del buffer size Memoria");
        free(valoresSerializados->buffer);
        free(valoresSerializados);
        return NULL;
    }

    valoresSerializados->buffer->stream = malloc(valoresSerializados->buffer->size);

    if (recv(unSocket, valoresSerializados->buffer->stream, valoresSerializados->buffer->size, MSG_WAITALL) <= 0) {
        log_error(logger_cpu, "Error al recibir el contenido del buffer stream Memoria");
        free(valoresSerializados->buffer);
        free(valoresSerializados);
        return NULL;
    }

    void* valores = NULL;
    void* streamAux = valoresSerializados->buffer->stream;

    switch (valoresSerializados->codigo_operacion)
    {
    case P_INSTRUCCION:
        int nextInstruction_length = 0;
        memcpy(&nextInstruction_length, streamAux, sizeof(int));
        streamAux += sizeof(int);
        char* nextInstruction = malloc(nextInstruction_length);
        valores = malloc(nextInstruction_length);
        memcpy(nextInstruction, streamAux, nextInstruction_length);
        nextInstruction[nextInstruction_length] = '\0';
        valores = nextInstruction;
        break;
    case R_MEM:
        uint32_t bytesEnviados = 0;
        memcpy(&bytesEnviados, streamAux, sizeof(uint32_t));
        streamAux += sizeof(uint32_t);
        valores = malloc(sizeof(uint32_t));
        memcpy(valores, &bytesEnviados, sizeof(uint32_t));
        break;
    case TAM_PAGS:
        memcpy(&tam_pags, streamAux, sizeof(int));
        streamAux += sizeof(uint32_t);
        memcpy(&cant_entradas_tabla, streamAux, sizeof(int));
        streamAux += sizeof(uint32_t);
        memcpy(&cant_niveles, streamAux, sizeof(int));
        break;
    case OK:
        break;
    default:
        break;
    }

    free(valoresSerializados->buffer->stream);
    free(valoresSerializados->buffer);
    free(valoresSerializados);

    return valores;
}

void recibirOKMemoria(int unSocket)
{
    t_paquete* valoresSerializados = malloc(sizeof(t_paquete));
    recv(unSocket, &(valoresSerializados->codigo_operacion), sizeof(int), MSG_WAITALL);
    if(valoresSerializados->codigo_operacion == OK) log_info(logger_cpu,"respuesta OK");
    else log_info(logger_cpu,"respuesta no OK");
    free(valoresSerializados);
}

/* CHECK INTERRUPT */
void chequeoInterrupcion(int pid)
{   
    int* punteroInterrupcion = (int*)recibirPaqueteKernel(fd_conexion_server_interrupt);
    int interrupcionRecibida = *punteroInterrupcion;

    if (interrupcionRecibida == pid && ciclo != 0)
    {
        log_info(logger_obligatorio_cpu, "## Llega interrupción al puerto Interrupt");
        enviarPaqueteKernel(fd_conexion_server_interrupt, INTERRUPCION, pid_pc);
        ciclo = 0;
    }
    
    return;
}

/* TERMINAR PROGRAMA */
void terminar_programa()
{    
    liberar_conexion(fd_conexion_server_memoria, logger_cpu);
    liberar_conexion(fd_conexion_server_dispatch, logger_cpu);
    liberar_conexion(fd_conexion_server_interrupt, logger_cpu);

    if (cache_habilitada) {
    flush_cache_a_memoria(); // Escribir datos sucios antes de terminar
        for (int i = 0; i < entradas_cache; i++) {
            if (cache_memoria[i].contenido != NULL) {
                free(cache_memoria[i].contenido);
            }
        }
    free(cache_memoria);
    }

    log_destroy(logger_cpu);
    log_destroy(logger_obligatorio_cpu);
	config_destroy(config_cpu);
}

/* EXTRAS */
instruction_code getInstructionCode(char* instr)
{
    if (strcmp(instr, "NOOP") == 0) return NOOP;
    else if (strcmp(instr, "READ") == 0) return READ;
    else if (strcmp(instr, "WRITE") == 0) return WRITE;
    else if (strcmp(instr, "GOTO") == 0) return GOTO;
    else if (strcmp(instr, "INIT_PROC") == 0) return INIT_PROC;
    else if (strcmp(instr, "DUMP_MEMORY") == 0) return DUMP_MEMORY;
    else if (strcmp(instr, "IO") == 0) return IO;
    else if (strcmp(instr, "EXIT") == 0) return EXIT;
    return -1;  // Caso por defecto para una instrucción no válida
}

tlb* _find_marco_by_page(t_list* TransLookasideBuffer, int page)
{
    bool _number_page(void* ptr) {
        tlb* nodo = (tlb*) ptr;
        return nodo->pag == page;
    }
    return list_find(TransLookasideBuffer, (void *)_number_page);
}

void agrego_entrada_tlb(tlb* entrada, int pagina, char* marco)
{
    entrada->pag = pagina;
    entrada->marco = marco;
    list_add(TransLookasideBuffer, entrada);
    return;
}

int _index_entrada_tlb(tlb* entrada)
{
    int index = 0;
    t_list_iterator* iterator = list_iterator_create(TransLookasideBuffer);
    while(list_iterator_has_next(iterator)) {
        tlb* element = (tlb*)list_iterator_next(iterator);
        if(element != entrada) index++;
    }
    list_iterator_destroy(iterator);
    return index+1;
}

// Busca una página en la caché y devuelve su índice en el array.
// Devuelve -1 si no la encuentra (Cache Miss).
static int find_pagina_in_cache(int pagina)
{
    for (int i = 0; i < entradas_cache; i++) {
        if (cache_memoria[i].pagina == pagina) {
            return i; // Cache Hit
        }
    }
    return -1; // Cache Miss
}

char* armar_df_string(int marco, int despl) {
    // Devuelve un string como "123/45". ¡Recuerda liberarlo después de usarlo!
    return string_from_format("%d/%d", marco, despl);
}