CPU/MEMORIA

codigo de solicitudes/instrucciones CPU - MEMORIA

case ACTUALIZAR_PC: y case P_INSTRUCCION: 
    Se envia PID y program counter actulizado

    -P_INSTRUCCION: memoria devuelve la linea de instruccion pedida
    -ACTUALIZAR_PC: memoria no devuelve nada

case R_MEM:
    Se envia direccion fisica y el tamaño a leer
    Memoria devuelve la cadena de caracteres correspondiente al tamaño

case W_MEM:
    Se envia direccion fisica y los datos a escribir en memoria
    Memoria devuelve un OK

case PAG_COMPLETA:
    En caso que se CPU tenga una cache habilitada, 
    se omiten los casos de R_MEM Y W_MEM. CPU envia marco o DF

    Memoria devuelve todo el contenido que tenga el marco

case MARCO:
    Se envia direccion fisica

    Memoria devuelve solo el marco

case ACTUALIZAR_MEM:
    Se envia el marco y el contenido nuevo del marco,
    memoria tiene que reemplazar el contenido viejo por el nuevo

    Memoria devuelve OK


IO/KERNEL
    Cuando Kernel le envia una peticion a IO le envia en el cod operacion = 4, pid y el sleeping_time
    IO devuelve el pid como confirmacion que termino la tarea

typedef enum{
    PROCESSO,
    INTERRUPCION,
    SYSCALL,
    NEW_CPU,
} op_code_C_K;


case PROCESSO:
    Se lo envia kernel a cpu cuando se crea un proceso
    
    kernel envia el pid del proceso y el pc

case INTERRUPCION:
    se lo envia kernel a cpu, cuando hay una interrupcion

    kernel envia el pid del proceso

    cpu devuelve el pid como un OK

case SYSCALL:
    cuando cpu interpreta que es una syscall 
    
    cpu envia a kernel la linea de instruccion enviada por memoria, hace como de pasa manos para que kernel administre la syscall como quiera

    ****haciendo esto me dicuenta que falta algo mas en el check, voy a tratar de hacer lo hoy ****

case NEW_CPU:
    lo envia cpu a kernel

    cpu envia a kernel el identificador del cpu cuando se ejecuta
    ➜ ~ ./bin/cpu [identificador]

    ****Kernel podria devolver un OK o un no dependen como quieran****




Te marco lo que tengo en CPU y lo que deberia recibir cuando envio ese codigo.

- P_INSTRUCCION, esta OK. Te pido la proxima intruccion vos me mandas el numero de instruccion que pido

- R_MEM. Hay problema. Te paso pid (int), direccion fisica (char*) tamaño (char*), vos los recibis como tal. Ahora cuando me envias el contenido leido usas
    enviar_paquete_instruccion(socket, contenido, logger_memoria, config_data_memoria.RETARDO_MEMORIA);
y dentro de la funcion pones el codigo de operacion P_INSTRUCCION, esto será un error de comunicacion en las pruebas.

- W_MEM. Hay problema. Te paso pid (int), direccion fisica (char*) tamaño (char*), memoria cree que la direccion fisica que le llega es un int. La direccion fisica que te envio es un char* porque te envio una direccion fisica de esta forma "5/3" 5 es el marco y 3 el desplazamiento.
Tambien pasa lo mismo que con R_MEM, usas enviar_paquete_instruccion con el codigo de operacion P_INSTRUCCION

- PAG_COMPLETA. Hay confusion. Este codigo de operacion lo utilizo cuando CPU opera con una cache y necesita pedirle a memoria la pagina completa. Aca no se que es lo que idearon porque memoria tiene
    recibir_pagina_completa y recibir_actualizar_memoria que pareceria ser que tienen la misma logica
aca envio pid (int), marco (int), no hace falta la direccion fisica, con el marco es suficiente

- ACTUALIZAR_MEM. Hay confusion. Por lo dicho en el anterior. Aca envio pid (int), marco (int), contenido (char*). Aca memoria piensa que le llega un marco formato char* y le estoy enviando un int

- TAM_PAGS. Apenas CPU hace handshake con memoria, memoria debe enviarme estos parametros, porque si no no puede hacer las operaciones de la MMU:
TAM_PAGINA
ENTRADAS_POR_TABLA
CANTIDAD_NIVELES
en formato int los tres


Porfavor chequear fanciones de recibirpaquetememoria y enviarpaquetememoria para poner esto en orden y fiajate eso de enviar_paquete_instruccion










#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>
#include <unistd.h>
#include <string.h>

// --- MOCK KERNEL ---

void* mock_kernel_server(void* arg) {
    int fd_servidor_dispatch = iniciar_servidor("127.0.0.1", puerto_escucha_dispatch, logger_cpu, "cpu");
    int fd_servidor_interrupt = iniciar_servidor("127.0.0.1", puerto_escucha_interrupt, logger_cpu, "cpu");

    if (fd_servidor_dispatch == -1 || fd_servidor_interrupt == -1) {
        log_error(logger_cpu, "[Mock Kernel] No se pudieron iniciar los servidores. Abortando prueba.");
        return NULL;
    }
    
    log_info(logger_cpu, "[Mock Kernel] Esperando conexión de CPU en puerto DISPATCH...");
    int fd_cpu_dispatch = esperar_cliente(fd_servidor_dispatch, logger_cpu);
    
    log_info(logger_cpu, "[Mock Kernel] Esperando conexión de CPU en puerto INTERRUPT...");
    int fd_cpu_interrupt = esperar_cliente(fd_servidor_interrupt, logger_cpu);
    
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
    enviar_paquete(paquete_pcb, fd_cpu_dispatch, logger_cpu); // Necesitarás una función genérica enviar_paquete

    eliminar_paquete(paquete_pcb);

    // Esperar la syscall de vuelta
    log_info(logger_cpu, "[Mock Kernel] Esperando SYSCALL de la CPU...");
    t_paquete* paquete_recibido = recibir_paquete(fd_cpu_dispatch, logger_cpu); // Necesitarás una función genérica recibir_paquete
    
    if (paquete_recibido && paquete_recibido->codigo_operacion == SYSCALL) {
        log_info(logger_cpu, "[Mock Kernel] ¡ÉXITO! Se recibió una SYSCALL de la CPU.");
        // Podrías deserializar y verificar que es "IO DISCO 500"
    } else {
        log_error(logger_cpu, "[Mock Kernel] ERROR: Se esperaba una SYSCALL pero se recibió otro paquete o nada.");
    }
    
    if (paquete_recibido) eliminar_paquete(paquete_recibido);

    liberar_conexion(fd_cpu_dispatch, logger_cpu);
    liberar_conexion(fd_cpu_interrupt, logger_cpu);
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
    int fd_servidor_memoria = iniciar_servidor("127.0.0.1", puerto_memoria, logger_cpu, "cpu");
    if (fd_servidor_memoria == -1) {
        log_error(logger_cpu, "[Mock Memoria] No se pudo iniciar el servidor. Abortando prueba.");
        return NULL;
    }

    log_info(logger_cpu, "[Mock Memoria] Esperando conexión de CPU...");
    int fd_cpu_memoria = esperar_cliente(fd_servidor_memoria, logger_cpu);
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
    enviar_paquete(paquete_config, fd_cpu_memoria, logger_cpu);
    eliminar_paquete(paquete_config);


    while(1) {
        t_paquete* paquete_recibido = recibir_paquete(fd_cpu_memoria, logger_cpu);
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
    liberar_conexion(fd_cpu_memoria, logger_cpu);
    return NULL;
}


// --- MAIN DE PRUEBA ---

int main(int argc, char* argv[]) {
    // Es MUY importante que tu lógica de CPU no use el `argv[1]`
    // en la prueba, ya que no se lo pasaremos. O se lo pasas hardcodeado.
    identificador = "1"; 

    // Usar una función que lea "tests/cpu_test.config" o hardcodear los valores
    iniciar_parametros_globales(identificador); // Asegúrate que esta función lea el .config correcto
    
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

enviar_paquete_con_string(int fd_conexion, int codigo_operacion, char* instruccion)
{
    t_buffer* buffer = malloc(sizeof(t_buffer));
    int desplazamiento = 0;

    
    int instruccion_length = strlen(instruccion);

    buffer->size = 2 * sizeof(uint32_t) + instruccion_length;
    buffer->stream = malloc(buffer->size);
    memcpy(buffer->stream + desplazamiento, &(codigo_operacion), sizeof(int));
    desplazamiento += sizeof(int);
    memcpy(buffer->stream + desplazamiento, &(instruccion_length), sizeof(int));
    desplazamiento += sizeof(int);
    memcpy(buffer->stream + desplazamiento, instruccion, instruccion_length);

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

enviar_paquete_con_bytes(int fd_conexion, int codigo_operacion, char* cadena)
{
    t_buffer* buffer = malloc(sizeof(t_buffer));
    int desplazamiento = 0;

    
    int instruccion_length = strlen(instruccion);

    buffer->size = 2 * sizeof(uint32_t) + instruccion_length;
    buffer->stream = malloc(buffer->size);
    memcpy(buffer->stream + desplazamiento, &(codigo_operacion), sizeof(int));
    desplazamiento += sizeof(int);
    memcpy(buffer->stream + desplazamiento, &(instruccion_length), sizeof(int));
    desplazamiento += sizeof(int);
    memcpy(buffer->stream + desplazamiento, instruccion, instruccion_length);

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
