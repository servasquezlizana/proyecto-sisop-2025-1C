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