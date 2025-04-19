#include <stdio.h>
#include <pthread.h>
#include <utils/utils.h> 
#include <commons/log.h>
#include <commons/config.h>
#include <utils/utilsKernel.h>

t_log* logger_kernel;
t_config* config;

typedef struct {
    char* IP_MEMORIA;
    char* PUERTO_MEMORIA;
    char* IP_KERNEL;
    char* PUERTO_KERNEL_DISPATCH;
    char* PUERTO_KERNEL_INTERRUPT;
    char* PUERTO_IO;
    char* LOG_LEVEL;
} config_kernel;

// Carga del archivo de configuración
config_kernel cargar_config_kernel() {
    config = config_create("./kernel.config");
    config_kernel cfg;

    cfg.IP_MEMORIA = config_get_string_value(config, "IP_MEMORIA");
    cfg.PUERTO_MEMORIA = config_get_string_value(config, "PUERTO_MEMORIA");
    cfg.IP_KERNEL = config_get_string_value(config, "IP_KERNEL");
    cfg.PUERTO_KERNEL_DISPATCH = config_get_string_value(config, "PUERTO_ESCUCHA_DISPATCH");
    cfg.PUERTO_KERNEL_INTERRUPT = config_get_string_value(config, "PUERTO_ESCUCHA_INTERRUPT");
    cfg.PUERTO_IO = config_get_string_value(config, "PUERTO_ESCUCHA_IO");
    cfg.LOG_LEVEL = config_get_string_value(config, "LOG_LEVEL");

    return cfg;
}

void* atender_dispatch(void* ptr_socket) {
    int server_dispatch = *(int*)ptr_socket;
    int cliente_cpu_dispatch = esperar_cliente(server_dispatch, logger_kernel);

    recibirHandshake(2, 1, cliente_cpu_dispatch);
    //handshake_recibidos(2, cliente_cpu_dispatch);  // CPU
    //enviar_handshake(cliente_cpu_dispatch, 1);
    log_info(logger_kernel, "Conexión recibida en DISPATCH de CPU: socket %d", cliente_cpu_dispatch);

    return NULL;
}

void* atender_interrupt(void* ptr_socket) {
    int server_interrupt = *(int*)ptr_socket;
    int cliente_cpu_interrupt = esperar_cliente(server_interrupt, logger_kernel);
    recibirHandshake(5, 1, cliente_cpu_interrupt);

    //handshake_recibidos(5, cliente_cpu_interrupt);  // CPU
    //enviar_handshake(cliente_cpu_interrupt, 1);
    log_info(logger_kernel, "Conexión recibida en INTERRUPT de CPU: socket %d", cliente_cpu_interrupt);

    return NULL;
}

void* atender_io(void* ptr_socket) {
    int server_io = *(int*)ptr_socket;
    int cliente_io = esperar_cliente(server_io, logger_kernel);
    recibirHandshake(4, 1, cliente_io);

   // handshake_recibidos(4, cliente_io);  // IO
    //enviar_handshake(cliente_io, 1);
    log_info(logger_kernel, "Conexión recibida de IO: socket %d", cliente_io);

    return NULL;
}

// Envía el código de handshake (como int)
void enviar_handshake(int socket, int codigo_modulo) {
    send(socket, &codigo_modulo, sizeof(int), 0);
}

// Recibe handshake esperado (y valida que sea correcto)
void handshake_recibidos(int codigo_esperado, int socket) {
    int codigo_recibido;
    int bytes_recibidos = recv(socket, &codigo_recibido, sizeof(int), MSG_WAITALL);

    if (bytes_recibidos <= 0) {
        log_error(logger_kernel, "Error en handshake: no se pudo recibir nada del socket %d", socket);
        close(socket);
        exit(EXIT_FAILURE);
    }

    if (codigo_recibido != codigo_esperado) {
        log_error(logger_kernel, "Handshake inválido. Esperado %d, recibido %d", codigo_esperado, codigo_recibido);
        close(socket);
        exit(EXIT_FAILURE);
    }

    log_info(logger_kernel, "Handshake exitoso con código %d en socket %d", codigo_recibido, socket);
}

int main() {
    config_kernel config = cargar_config_kernel();

    t_log_level log_level = log_level_from_string(config.LOG_LEVEL);
    logger_kernel = log_create("kernel.log", "KERNEL", 1, log_level);

    // Conexión cliente a Memoria
    int conexion_memoria = crear_conexion(config.IP_MEMORIA, config.PUERTO_MEMORIA, logger_kernel, NULL);
    if (conexion_memoria == -1) {
        log_error(logger_kernel, "Error al conectar con Memoria");
        return 1;
    }

    // Handshake: soy Kernel (1)
    enviarHandshake(3, 1, conexion_memoria);
    //enviar_handshake(conexion_memoria, 1);
    log_info(logger_kernel, "Conectado exitosamente a Memoria por socket %d", conexion_memoria);

    // Servidores para CPU DISPATCH e INTERRUPT
    int server_dispatch = iniciar_servidor(NULL, config.PUERTO_KERNEL_DISPATCH, logger_kernel, "DISPATCH");
    int server_interrupt = iniciar_servidor(NULL,config.PUERTO_KERNEL_INTERRUPT, logger_kernel, "INTERRUPT");
    int server_io = iniciar_servidor(NULL,config.PUERTO_IO , logger_kernel, "IO");


    log_info(logger_kernel, "Kernel escuchando en DISPATCH (puerto %s) y INTERRUPT (puerto %s)", config.PUERTO_KERNEL_DISPATCH, config.PUERTO_KERNEL_INTERRUPT);

    pthread_t hilo_dispatch, hilo_interrupt, hilo_io;

    pthread_create(&hilo_dispatch, NULL, atender_dispatch, (void*)&server_dispatch);
    pthread_create(&hilo_interrupt, NULL, atender_interrupt, (void*)&server_interrupt);
    pthread_create(&hilo_io, NULL, atender_io, (void*)&server_io);


    pthread_join(hilo_dispatch, NULL);
    pthread_join(hilo_interrupt, NULL);
    pthread_join(hilo_io, NULL);

    // Finalización
    log_info(logger_kernel, "Finalizando Kernel");
    log_destroy(logger_kernel);
    close(conexion_memoria);
    close(server_dispatch);
    close(server_interrupt);
    close(server_io);
    return 0;
}