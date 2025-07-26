#!/bin/bash

# ==============================================================================
# run_all_tests.sh
#
# Script maestro para ejecutar todas las pruebas del TP en secuencia.
# Se recomienda ejecutar este script después de una compilación limpia.
# ==============================================================================

# Guardamos el directorio actual para poder volver a él
CWD=$(pwd)

# Función para imprimir un encabezado vistoso
print_header() {
    echo ""
    echo "========================================================================"
    echo "  $1"
    echo "========================================================================"
    echo ""
}

# Función para ejecutar una prueba individual
run_test() {
    local script_name=$1
    local test_name=$2

    print_header "INICIANDO: $test_name"
    
    # Comprobamos si el script de prueba existe y es ejecutable
    if [ -x "$script_name" ]; then
        # Ejecutamos el script de prueba. El script individual se encargará
        # de pedir la interacción del usuario con "read -p".
        ./"$script_name"
        
        # Pequeña pausa entre pruebas para que todo se asiente
        sleep 2 
    else
        echo "[ERROR] El script de prueba '$script_name' no se encontró o no es ejecutable."
        echo "Asegúrate de estar en la carpeta 'pruebas' y de haber usado 'chmod +x *.sh'"
        exit 1
    fi
    
    print_header "FINALIZADA: $test_name"
}

# --- INICIO DE LA EJECUCIÓN DE PRUEBAS ---

# 0. Compilar el proyecto (¡Paso fundamental!)
print_header "PASO 0: COMPILANDO EL PROYECTO"
./0_compile.sh
if [ $? -ne 0 ]; then
    echo "[ERROR] La compilación falló. Abortando pruebas."
    exit 1
fi
echo "Compilación exitosa."

# 1. Ejecutar Prueba de Planificación Corto Plazo
run_test "1_run_test_corto_plazo.sh" "Prueba de Planificación Corto Plazo"

# 2. Ejecutar Prueba de Planificación Mediano/Largo Plazo
run_test "2_run_test_med_largo_plazo.sh" "Prueba de Planificación Mediano/Largo Plazo"

# 3. Ejecutar Prueba de Memoria SWAP
run_test "3_run_test_memoria_swap.sh" "Prueba de Memoria - SWAP"

# 4. Ejecutar Prueba de Memoria Caché
run_test "4_run_test_memoria_cache.sh" "Prueba de Memoria - Caché"

# 5. Ejecutar Prueba de Memoria TLB
run_test "5_run_test_memoria_tlb.sh" "Prueba de Memoria - TLB"

# 6. Ejecutar Prueba de Estabilidad General
run_test "6_run_test_estabilidad.sh" "Prueba de Estabilidad General"


# --- FIN DE LA EJECUCIÓN DE PRUEBAS ---
print_header "¡TODAS LAS PRUEBAS HAN FINALIZADO!"
