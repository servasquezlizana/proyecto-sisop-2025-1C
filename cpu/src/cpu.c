#include <utils/utilsCPU.h>
#include <utils/utils.h>

int main(int argc, char* argv[]) {
    identificador = argv[1];
    iniciar_parametros_globales();
    //iniciar_conexion_modulos();
    crear_estructuras_tlb_cache();
    pthread_t hilo_cicloDeEjecucion;
	pthread_create(&hilo_cicloDeEjecucion, NULL, (void*)cicloDeEjecucion, NULL);
    pthread_join(hilo_cicloDeEjecucion, NULL);
    terminar_programa();
    return EXIT_SUCCESS;
}

/* PARAMETROS */
void iniciar_parametros_globales()
{
    config_cpu = config_create("./cpu.config");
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
    char* nombre_cpu = string_new();
    string_append(&archivo_logger_obligatorio, "cpu_");
    string_append(&archivo_logger_obligatorio, identificador);
    string_append(&archivo_logger_obligatorio, "_log_obligatorio.log");
    string_append(&nombre_cpu, "cpu_");
    string_append(&nombre_cpu, identificador);
    
    logger_obligatorio_cpu = log_create(archivo_logger_obligatorio, nombre_cpu, 1, LOG_LEVEL_INFO);
    
    char* nombre_cpu_dup = string_duplicate(nombre_cpu);
    string_append(&nombre_cpu, "_logs.log");
   
    logger_cpu = log_create(nombre_cpu, nombre_cpu_dup, 1, LOG_LEVEL_INFO);

    free(archivo_logger_obligatorio);
    free(nombre_cpu);
    free(nombre_cpu_dup);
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
    enviarPaqueteKernel(fd_conexion_server_dispatch, NEW_CPU, identificador);
}

void canal_interrupt()
{
    fd_conexion_server_interrupt = crear_conexion(ip_kernel, puerto_escucha_interrupt, logger_cpu, "CANAL INTERRUPT");
    enviarHandshake(1, 5, fd_conexion_server_interrupt);
    enviarPaqueteKernel(fd_conexion_server_interrupt, NEW_CPU, identificador);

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
    if(tlb_habilitada) TransLookasideBuffer = list_create(); /* TLB */
    if(cache_habilitada) CACHE = list_create(); /* CACHE */
    return;
}

/* CICLO DE EJECUCION */
void cicloDeEjecucion()
{
    while(!ciclo)
    {
        pid_pc = NULL;
        pid_pc = (PID_PC*)recibirPaqueteKernel(fd_conexion_server_dispatch);
        log_info(logger_cpu, "## %s ## PID: %d - Llego del kernel", identificador, pid_pc->pid);

        while (ciclo) {    
            log_info(logger_obligatorio_cpu, "## %s ## PID: %d - FETCH - Program Counter: %d", identificador, pid_pc->pid, pid_pc->pc);
            enviarPaqueteMemoria(fd_conexion_server_memoria, P_INSTRUCCION, pid_pc, NULL, NULL);
            char* cmdLine = (char*)recibirPaqueteMemoria(fd_conexion_server_memoria);
            decodeExecute(cmdLine);
            chequeoInterrupcion(pid_pc->pid);
        }
        
    }

    return;
}

void decodeExecute(char* cmdLine)
{
    char** cmd = string_split(cmdLine, " ");
    instruction_code instr_code = getInstructionCode(cmd[0]);
   
    switch(instr_code) {
        case NOOP:
            log_info(logger_obligatorio_cpu, "## %s ## PID: %d - Ejecutando: %s", identificador, pid_pc->pc, cmd[0]);
            break;
        case WRITE:
            ejecutar_write(cmd[1], cmd[2]);
            log_info(logger_obligatorio_cpu, "## %s ## PID: %d - Ejecutando: %s - %s %s", identificador, pid_pc->pc, cmd[0], cmd[1], cmd[2]);
            break;
        case READ:
            log_info(logger_obligatorio_cpu, "## %s ## PID: %d - Ejecutando: %s - %s %s", identificador, pid_pc->pc, cmd[0], cmd[1], cmd[2]);
            break;
        case GOTO:
            log_info(logger_obligatorio_cpu, "## %s ## PID: %d - Ejecutando: %s - %s", identificador, pid_pc->pc, cmd[0], cmd[1]);
            pid_pc->pc = strtoul(cmd[1], NULL, 10);
            break;
        default:
            log_info(logger_obligatorio_cpu, "## %s ## PID: %d - Ejecutando: %s - %s", identificador, pid_pc->pc, cmd[0], cmd[1]);
            enviarPaqueteKernel(fd_conexion_server_dispatch, SYSCALL, cmdLine);
            if(cache_habilitada) actualizar_memoria();
            pid_pc->pc++;
            ciclo = 0;
            break;
    }
    string_array_destroy(cmd);
    return;
}

void ejecutar_write(char* direccion_logica, char* datos)
{
    int desplazamiento = 0, pagina = 0, caso = 0;
    char* d_logica = DL_string((int)strtoul(direccion_logica, NULL, 10), &desplazamiento, &pagina);

    if (admin_cache(pagina) < 0){ caso = 1;} else if (admin_tlb(pagina) > 0){ caso = 2;}

    switch (caso)
    {
    case 1: /* ENCUENTRA EN CACHE */ 
            cache* elemento_cache = _find_cache_by_page(CACHE, pagina);
            char* contenido = elemento_cache->contenido;
            char* parte_a_reemplazar = string_substring(contenido, desplazamiento, string_length(datos));
            char* contenido_nuevo = string_replace(contenido, datos, parte_a_reemplazar);
            char* copia_contenido = contenido;
            elemento_cache->contenido = contenido_nuevo;
            free(parte_a_reemplazar);
            free(copia_contenido);
            
            char *marco3;
            tlb *elemento_tlb2 = _find_marco_by_page(TransLookasideBuffer, pagina);

            if (elemento_tlb2 == NULL)
            {
                enviarPaqueteMemoria(fd_conexion_server_memoria, MARCO, d_logica, NULL, NULL);
                marco3 = recibirPaqueteMemoria(fd_conexion_server_memoria);
            }else
            { 
                marco3 = string_duplicate(elemento_tlb2->marco);
                if (!memcmp(reemplazo_tlb,"LRU", 3))
                {
                    tlb* elemento_removido = (tlb*)list_remove(TransLookasideBuffer, _index_entrada_tlb(elemento_tlb2));
                    list_add(TransLookasideBuffer, elemento_removido);
                }
            }

            if(tlb_habilitada){ tlb_w(pagina, marco3); }/* TLB habilitada, guardo el marco con la pagina */

            string_append(&marco3, "/");
            string_append(&marco3, string_itoa(desplazamiento));

            log_info(logger_obligatorio_cpu, "## %s ## PID: %d - Acción: ESCRITURA - Dirección Física: %s - Valor: %s", identificador, pid_pc->pid, quitar_barras_y_concatenar(marco3), datos);

        break;

    case 2: /* NO ENCUENTRA EN CACHE, SI EN TLB */
            int caso = PAG_COMPLETA;
            char *pagina_completa;
            tlb *elemento_tlb = _find_marco_by_page(TransLookasideBuffer, pagina);
            char *marco = string_duplicate(elemento_tlb->marco);

            string_append(&marco, "/");
            string_append(&marco, string_itoa(desplazamiento)); /*marco se convierte df*/
            
            if(!cache_habilitada){ caso = W_MEM; }  /*  cache deshabilitada, mem hace el correspondiente read o write envio a mem df y datos */

            enviarPaqueteMemoria(fd_conexion_server_memoria, caso, marco, datos, NULL);

            if (!cache_habilitada){ recibirOKMemoria(fd_conexion_server_memoria); 
            }else
            {
                pagina_completa = (char*)recibirPaqueteMemoria(fd_conexion_server_memoria);
                char* parte_a_reemplazar = string_substring(pagina_completa, desplazamiento, string_length(datos));
                char* pagina_modificada = string_replace(pagina_completa, datos, parte_a_reemplazar);
                mem_cache_w(pagina, pagina_modificada);
                free(parte_a_reemplazar);
                free(pagina_completa);
            }

            if (!memcmp(reemplazo_tlb,"LRU", 3))
            {
                tlb* elemento_removido = (tlb*)list_remove(TransLookasideBuffer, _index_entrada_tlb(elemento_tlb));
                list_add(TransLookasideBuffer, elemento_removido);
            }

            free(marco);
            log_info(logger_obligatorio_cpu, "## %s ## PID: %d - Acción: ESCRITURA - Dirección Física: %s - Valor: %s", identificador, pid_pc->pid, quitar_barras_y_concatenar(marco), datos);
        break;

    case 0: /* NO ENCUENTRA PAGINA EN LA CACHE NI EN LA TLB */
            int caso2 = PAG_COMPLETA;
            char *pagina_completa2;
            enviarPaqueteMemoria(fd_conexion_server_memoria, MARCO, d_logica, NULL, NULL);
            char *marco2 = recibirPaqueteMemoria(fd_conexion_server_memoria);

            string_append(&marco2, "/");
            string_append(&marco2, string_itoa(desplazamiento)); /*marco se convierte df*/
            
            if(!cache_habilitada){ caso2 = W_MEM; } /*  cache deshabilitada, mem hace el correspondiente read o write envio a mem df y datos */ 

            enviarPaqueteMemoria(fd_conexion_server_memoria, caso2, marco2, datos, NULL);

            if (!cache_habilitada){ recibirOKMemoria(fd_conexion_server_memoria);
            }else
            {
                pagina_completa2 = (char*)recibirPaqueteMemoria(fd_conexion_server_memoria);
                char* parte_a_reemplazar = string_substring(pagina_completa2, desplazamiento, string_length(datos));
                char* pagina_modificada = string_replace(pagina_completa2, datos, parte_a_reemplazar);
                mem_cache_w(pagina, pagina_modificada);
                free(parte_a_reemplazar);
                free(pagina_completa2);
            }

            if(tlb_habilitada){ tlb_w(pagina, marco2); }/* TLB habilitada, guardo el marco con la pagina */

            log_info(logger_obligatorio_cpu, "## %s ## PID: %d - Acción: Lectura - Dirección Física: %s - Valor: %s", identificador, pid_pc->pid, quitar_barras_y_concatenar(marco2), datos);
        break;
    default:
        break;
    }
}

void ejecutar_read(char* direccion_logica, char* tamanio)
{
    int desplazamiento = 0, pagina = 0, caso = 0;
    char* d_logica = DL_string((int)strtoul(direccion_logica, NULL, 10), &desplazamiento, &pagina);

    if (admin_cache(pagina) < 0){ caso = 1;} else if (admin_tlb(pagina) > 0){ caso = 2;}

    switch (caso)
    {
    case 1: /* ENCUENTRA EN CACHE */
            char *marco3;
            cache* elemento_cache = _find_cache_by_page(CACHE, pagina);
            char* contenido = elemento_cache->contenido;
            char* parte_a_leer = string_substring(contenido, desplazamiento, atoi(tamanio));

            tlb *elemento_tlb2 = _find_marco_by_page(TransLookasideBuffer, pagina);

            if (elemento_tlb2 == NULL)
            {
                enviarPaqueteMemoria(fd_conexion_server_memoria, MARCO, d_logica, NULL, NULL);
                marco3 = recibirPaqueteMemoria(fd_conexion_server_memoria);
            }else
            {
                marco3 = string_duplicate(elemento_tlb2->marco);
                if (!memcmp(reemplazo_tlb,"LRU", 3))
                {
                    tlb* elemento_removido = (tlb*)list_remove(TransLookasideBuffer, _index_entrada_tlb(elemento_tlb2));
                    list_add(TransLookasideBuffer, elemento_removido);
                }
            }

            string_append(&marco3, "/");
            string_append(&marco3, string_itoa(desplazamiento)); /*marco se convierte df*/

            log_info(logger_obligatorio_cpu, "## %s ## PID: %d - Acción: Lectura - Dirección Física: %s - Valor: %s", identificador, pid_pc->pid, quitar_barras_y_concatenar(marco3), parte_a_leer);
            free(parte_a_leer);
        break;

    case 2: /* NO ENCUENTRA EN CACHE, SI EN TLB */
            int caso = PAG_COMPLETA;
            char *pagina_completa;
            tlb *elemento_tlb = _find_marco_by_page(TransLookasideBuffer, pagina);
            char *marco = string_duplicate(elemento_tlb->marco);

            if(!cache_habilitada)
            { /*  cache deshabilitada, mem hace el correspondiente read o write envio a mem df y datos */ 
            string_append(&marco, "/");
            string_append(&marco, string_itoa(desplazamiento)); /*marco se convierte df*/
            caso = R_MEM;
            }

            enviarPaqueteMemoria(fd_conexion_server_memoria, caso, marco, tamanio, NULL);

            if (!cache_habilitada){recibirOKMemoria(fd_conexion_server_memoria);}
            else
            {
                pagina_completa = (char*)recibirPaqueteMemoria(fd_conexion_server_memoria);
                mem_cache_w(pagina, pagina_completa);
            }

            if (!memcmp(reemplazo_tlb,"LRU", 3))
            {
                tlb* elemento_removido = (tlb*)list_remove(TransLookasideBuffer, _index_entrada_tlb(elemento_tlb));
                list_add(TransLookasideBuffer, elemento_removido);
            }
        break;

    case 0: /* NO ENCUENTRA PAGINA EN LA CACHE NI EN LA TLB */
            int caso2 = PAG_COMPLETA;
            char *pagina_completa2_parte_a_leer;
            enviarPaqueteMemoria(fd_conexion_server_memoria, MARCO, d_logica, NULL, NULL);
            char *marco2 = recibirPaqueteMemoria(fd_conexion_server_memoria);
            
            char *marco2_dup = string_duplicate(marco2);
            string_append(&marco2_dup, "/");
            string_append(&marco2_dup, string_itoa(desplazamiento)); /*marco se convierte df*/

            if(!cache_habilitada){ caso2 = R_MEM; } /*  cache deshabilitada, mem hace el correspondiente read o write envio a mem df y datos */ 
        
            enviarPaqueteMemoria(fd_conexion_server_memoria, caso2, marco2_dup, tamanio, NULL);

            pagina_completa2_parte_a_leer = (char*)recibirPaqueteMemoria(fd_conexion_server_memoria);

            char* parte_a_leer1;

            if (cache_habilitada) /* CACHE habilitada guardo la pagina */
            {
                mem_cache_w(pagina, pagina_completa2_parte_a_leer);
                parte_a_leer1 = string_substring(pagina_completa2_parte_a_leer, desplazamiento, atoi(tamanio));
            } 
            else parte_a_leer1 = string_substring(pagina_completa2_parte_a_leer, desplazamiento, atoi(tamanio));
            
            if(tlb_habilitada){ tlb_w(pagina, marco2); }/* TLB habilitada, guardo el marco con la pagina */
               
            log_info(logger_obligatorio_cpu, "## %s ## PID: %d - Acción: Lectura - Dirección Física: %s - Valor: %s", identificador, pid_pc->pid, quitar_barras_y_concatenar(marco2), parte_a_leer1);

        break;    
    }
}

/* Recrear DL para Mem o CACHE */
char* DL_string(int direccion_logica, int* nro_pagina, int* desplazamiento)
{
    int indice = 0;
    *nro_pagina = (int)floor(direccion_logica / tam_pags);
    *desplazamiento = (int)floor(direccion_logica / tam_pags);
    char* direccion_logica_char = string_new();
    for (size_t X = 1; X <= cant_niveles; X++)
    {   
        int potencia = (int)pow(cant_entradas_tabla, (cant_niveles - X));
        indice = (int)floor((*nro_pagina) / potencia);
        string_append(&direccion_logica_char, string_itoa(indice % cant_entradas_tabla));
        string_append(&direccion_logica_char, "/");
        indice = 0;
    }
    char* desplazamiento_char = string_itoa((*desplazamiento));
    string_append(&direccion_logica_char, string_itoa((*desplazamiento)));
    free(desplazamiento_char);   
    return direccion_logica_char;
}

/* Translation Lookside Buffer */
int admin_tlb(int pagina)
{
    if(!tlb_habilitada) return 1; /* TLB DESHABILITADA */
    if(list_is_empty(TransLookasideBuffer)) return 2; /* TLB VACIA */

    tlb* entrada_en_tlb= _find_marco_by_page(TransLookasideBuffer, pagina);

    if (entrada_en_tlb != NULL) return -3; /* ENCUENTRA ENTRADA */

    /*  LLEGA HASTA ACA CUANDO entrada_en_tlb == NULL, por ende
        NO ENCUENTRA LA ENTRADA, SE FIJA SI LA TLB ESTA LLENA PARA
        REEMPLAZAR UNA ENTRADA VIEJA POR LA NUEVA ENTRADA QUE PREGUNTO */
    if (list_size(TransLookasideBuffer) == entradas_cache){
        if (!memcmp(reemplazo_tlb,"FIFO", 4)) return 4; 
        if (!memcmp(reemplazo_tlb,"LRU", 3)) return 5;
    }

    return 0; 
}

void tlb_w(int pagina, char* marco)
{
    tlb* entrada_tlb = malloc(sizeof(tlb));
    int tlb_code = admin_tlb(pagina);
    switch (tlb_code)
    {
    case 0:
    case 2:
        /* CARGO UNA NUEVA ENTRADA EN TLB */
        agrego_entrada_tlb(entrada_tlb, pagina, marco);
        break;
    case 1:
        /* CACHE DESHABILITADA */
        break;
    case 4: /* REEMPLAZO */
    case 5:
        tlb* elemento_removido = (tlb*)list_remove(TransLookasideBuffer, 0);
        free(elemento_removido);
        /* CARGO UNA NUEVA ENTRADA EN CACHE */
        agrego_entrada_tlb(entrada_tlb, pagina, marco);
        break;
    default:
        break;
    }
    return;
}

/* Cache */
int admin_cache(int pagina)
{
    if(!cache_habilitada) return 1; /* CACHE DESHABILITADA */
    if(list_is_empty(CACHE)) return 2; /* CACHE VACIA */

    cache* entrada_en_cache = _find_cache_by_page(CACHE, pagina);

    if (entrada_en_cache != NULL) return -3; /* ENCUENTRA ENTRADA */

    /*  LLEGA HASTA ACA CUANDO entrada_en_cache == NULL, por ende
        NO ENCUENTRA LA ENTRADA, SE FIJA SI LA CACHE ESTA LLENA PARA
        REEMPLAZAR UNA ENTRADA VIEJA POR LA NUEVA ENTRADA QUE PREGUNTO */
    if (list_size(CACHE) == entradas_cache){
        if (!memcmp(reemplazo_cache,"CLOCK-M", 7)) return 4; 
        if (!memcmp(reemplazo_cache,"CLOCK", 5)) return 5;
    }

    return 0; /* HAY ESPACIO EN LA CACHE, SE PUEDE AGREGAR UN NUEVA ENTRADA TRANQUILAMENTE */
}

void mem_cache_w(int pagina, char* datos)
{
    cache* entrada_cache = malloc(sizeof(cache));
    int cache_code = admin_cache(pagina);
    switch (cache_code)
    {
    case 0:
    case 2:
        /* CARGO UNA NUEVA ENTRADA EN CACHE */
        agrego_entrada_cache(entrada_cache, pagina, datos);
        break;
    case 1:
        /* CACHE DESHABILITADA */
        break;
    case -3:
        entrada_cache = _find_cache_by_page(CACHE, pagina);
        entrada_cache->contenido = datos;
        entrada_cache->M = 1;
        entrada_cache->R = 1;
        break;
    case 4:
        reemplazarEntrada(4);
        /* CARGO UNA NUEVA ENTRADA EN CACHE */
        agrego_entrada_cache(entrada_cache, pagina, datos);
        break;
    case 5:
        reemplazarEntrada(5);

        /* CARGO UNA NUEVA ENTRADA EN CACHE */
        agrego_entrada_cache(entrada_cache, pagina, datos);        
        break;
    default:
        break;
    }
    return;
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
    case ACTUALIZAR_PC:
    case P_INSTRUCCION:
        PID_PC* valores = (PID_PC*)valoresAEnviar;
        buffer->size = 2 * sizeof(uint32_t);
        buffer->stream = malloc(buffer->size);
        memcpy(buffer->stream + desplazamiento, &(valores->pid), sizeof(int));
        desplazamiento += sizeof(int);
        memcpy(buffer->stream + desplazamiento, &(valores->pc), sizeof(int));
        break;
    case R_MEM:
        char* direccion_fisica1 = (char *) valoresAEnviar;
        int direccion_fisica1_length = strlen(direccion_fisica1);
        char* tamanio = (char*) masValores;
        int tamanio_length = strlen(tamanio);
        buffer->size = 2 * sizeof(uint32_t) + direccion_fisica1_length + tamanio_length;
        buffer->stream = malloc(buffer->size);
        memcpy(buffer->stream + desplazamiento, &direccion_fisica1_length, sizeof(uint32_t));
        desplazamiento += sizeof(uint32_t);
        memcpy(buffer->stream + desplazamiento, direccion_fisica1, direccion_fisica1_length);
        desplazamiento += direccion_fisica1_length;
        memcpy(buffer->stream + desplazamiento, &tamanio_length, sizeof(uint32_t));
        desplazamiento += sizeof(uint32_t);
        memcpy(buffer->stream + desplazamiento, tamanio, tamanio_length);
        free(direccion_fisica1);
        free(tamanio);
        break;
    case W_MEM:
        char* direccion_fisica2 = (char *) valoresAEnviar;
        int direccion_fisica2_length = strlen(direccion_fisica2);
        char* datos = (char*) masValores;
        int datos_length = strlen(datos);
        buffer->size = 2 * sizeof(uint32_t) + direccion_fisica2_length + datos_length;
        buffer->stream = malloc(buffer->size);
        memcpy(buffer->stream + desplazamiento, &direccion_fisica2_length, sizeof(uint32_t));
        desplazamiento += sizeof(uint32_t);
        memcpy(buffer->stream + desplazamiento, direccion_fisica2, direccion_fisica2_length);
        desplazamiento += direccion_fisica2_length;
        memcpy(buffer->stream + desplazamiento, &datos_length, sizeof(uint32_t));
        desplazamiento += sizeof(uint32_t);
        memcpy(buffer->stream + desplazamiento, datos, datos_length);
        free(direccion_fisica2);
        free(datos);
        break;    
    case PAG_COMPLETA:
        char* direccion_fisica3 = (char*)valoresAEnviar;
        int direccion_fisica3_length = strlen(direccion_fisica3);
        buffer->size = sizeof(uint32_t) + direccion_fisica3_length;
        buffer->stream = malloc(buffer->size);
        memcpy(buffer->stream + desplazamiento, &direccion_fisica3_length, sizeof(uint32_t));
        desplazamiento += sizeof(uint32_t);
        memcpy(buffer->stream + desplazamiento, direccion_fisica3, direccion_fisica3_length);
        break;
    case MARCO:
        char* direccion_logica = (char *) valoresAEnviar;
        int direccion_logica_length = strlen(direccion_logica);
        buffer->size = sizeof(uint32_t) + direccion_logica_length;
        buffer->stream = malloc(buffer->size);
        memcpy(buffer->stream + desplazamiento, &direccion_logica_length, sizeof(uint32_t));
        desplazamiento += sizeof(uint32_t);
        memcpy(buffer->stream + desplazamiento, direccion_logica, direccion_logica_length);
        break;
    case ACTUALIZAR_MEM:
        char* marco = (char *) valoresAEnviar;
        int marco_length = strlen(marco);
        char* pagina = (char*) masValores;
        int pagina_length = strlen(pagina);
        buffer->size = 2 * sizeof(uint32_t) + marco_length + pagina_length;
        buffer->stream = malloc(buffer->size);
        memcpy(buffer->stream + desplazamiento, &marco_length, sizeof(uint32_t));
        desplazamiento += sizeof(uint32_t);
        memcpy(buffer->stream + desplazamiento, marco, marco_length);
        desplazamiento += marco_length;
        memcpy(buffer->stream + desplazamiento, &pagina_length, sizeof(uint32_t));
        desplazamiento += sizeof(uint32_t);
        memcpy(buffer->stream + desplazamiento, pagina, pagina_length);
        free(marco);
        free(pagina);
        break;
    default:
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

void actualizar_memoria()
{
    t_list_iterator* iterator = list_iterator_create(CACHE);
    while(list_iterator_has_next(iterator)) {
        cache* element = (cache*)list_iterator_next(iterator);
        enviarPaqueteMemoria(fd_conexion_server_memoria, ACTUALIZAR_MEM, &element->pagina, &element->contenido, NULL);
        recibirOKMemoria(fd_conexion_server_memoria);
    }
    list_iterator_destroy(iterator);
    list_clean_and_destroy_elements(CACHE, (void*)entrada_destroy);
    return;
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
            free(cmdLine);        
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
        case INTERRUPCION:
            int pid;
            *pid = (int*)valoresAEnviar;
            buffer->size = sizeof(uint32_t);
            buffer->stream = malloc(buffer->size);
            memcpy(buffer->stream + desplazamiento, &pid, sizeof(uint32_t));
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
        int pid;
        memcpy(&pid, streamAux, sizeof(int));
        valores = *pid;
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
    int interrupcionRecibida = 0;
    interrupcionRecibida = (int*)recibirPaqueteKernel(fd_conexion_server_interrupt);

    if (interrupcionRecibida == pid && ciclo != 0)
    {
        log_info(logger_obligatorio_cpu, "## Llega interrupción al puerto Interrupt");
        enviarPaqueteKernel(fd_conexion_server_interrupt, INTERRUPCION, interrupcionRecibida);
        if(cache_habilitada) actualizar_memoria();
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
    log_destroy(logger_cpu);
    log_destroy(logger_obligatorio_cpu);
	config_destroy(config_cpu);
}

/* EXTRAS */
char* quitar_barras_y_concatenar(char* stringg)
{
    // Paso 1: dividir el string en partes usando "/"
    char** partes = string_split(stringg, "/");

    // Paso 2: crear un nuevo string vacío para ir concatenando
    char* resultado = string_new();

    // Paso 3: recorrer las partes y concatenar
    for (int i = 0; partes[i] != NULL; i++) {
        string_append(&resultado, partes[i]);
    }

    // Paso 4: liberar el array de strings
    string_array_destroy(partes);

    // Paso 5: devolver el resultado final
    return resultado;
}

instruction_code getInstructionCode(char* instr)
{
    if (strcmp(instr, "NOOP") == 0) return NOOP;
    else if (strcmp(instr, "READ") == 0) return READ;
    else if (strcmp(instr, "WRITE") == 0) return WRITE;
    else if (strcmp(instr, "READ") == 0) return READ;
    else if (strcmp(instr, "GOTO") == 0) return GOTO;
    else if (strcmp(instr, "IO") == 0) return IO;
    else if (strcmp(instr, "INIT_PROC") == 0) return INIT_PROC;
    else if (strcmp(instr, "DUMP_MEMORY") == 0) return DUMP_MEMORY;
    else if (strcmp(instr, "IO") == 0) return IO;
    else if (strcmp(instr, "EXIT") == 0) return EXIT;
    return -1;  // Caso por defecto para una instrucción no válida
}

void reemplazarEntrada(int caso)
{
    cache* entradaNULL = NULL;
    cache* entrada_reemplazar = _find_for_reemplazo(CACHE, caso);

    if(entrada_reemplazar == entradaNULL)
    {
        t_list_iterator* iterator = list_iterator_create(CACHE);
        while (list_iterator_has_next(iterator))
        {
            cache* element = (cache*)list_iterator_next(iterator);
            element->R = 0;
        }
        list_iterator_destroy(iterator);
    }
    entrada_reemplazar = _find_for_reemplazo(CACHE, caso);
    enviarPaqueteMemoria(fd_conexion_server_memoria, ACTUALIZAR_MEM, entrada_reemplazar, NULL, NULL);
    recibirOKMemoria(fd_conexion_server_memoria);
    _destroy_by_reemplazo(CACHE, caso);
}

cache* _find_cache_by_page(t_list* CACHE, int pagina)
{
    bool _direccion_fisica_contains(void* ptr){
        cache* nodo = (cache*) ptr;
        return nodo->pagina == pagina;
    }
    return list_find(CACHE, (void*)_direccion_fisica_contains);
}

cache* _find_for_reemplazo(t_list* CACHE, int caso)
{
    bool _reemplazo(void* ptr){
        cache* nodo = (cache*) ptr;
        if (caso == 4) return (nodo->R == 0) && (nodo->M == 0);
        if (caso == 5) return (nodo->R == 0);
    }
    return list_find(CACHE, _reemplazo);
}

void _destroy_by_reemplazo(t_list* CACHE, int caso)
{
    bool _reemplazo(void* ptr){
        cache* nodo = (cache*) ptr;
        if (caso == 4) return (nodo->R == 0) && (nodo->M == 0);
        if (caso == 5) return (nodo->R == 0);
    }
    list_remove_and_destroy_by_condition(CACHE, _reemplazo, entrada_destroy);
    return;
}

static void entrada_destroy(void* ptr)
{
    cache* entrada = (cache*) ptr;
    free(entrada->contenido);
    free(entrada->direccion_fisica_asociada);
    free(entrada);
    return;
}

void agrego_entrada_cache(cache* entrada, int pagina, char* datos)
{
    entrada->contenido = datos; 
    entrada->pagina = pagina;
    entrada->M = 1;
    entrada->R = 1;
    list_add(CACHE, entrada);
    return;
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