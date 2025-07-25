#!/bin/bash

# ==============================================================================
# shared_config.sh
#
# Archivo de configuración central para todos los scripts de prueba.
# ¡¡MODIFICA ESTAS VARIABLES CON LOS VALORES DE TU ENTORNO!!
# ==============================================================================

# --- IPs y Puertos (usar 127.0.0.1 si todo corre en la misma máquina) ---
export IP_SHARED="127.0.0.1"
export PUERTO_MEMORIA="8002"
export PUERTO_KERNEL_DISPATCH="8001"
export PUERTO_KERNEL_INTERRUPT="8004"
export PUERTO_KERNEL_IO="8003"

# --- Rutas del Proyecto ---
# OJO: Se asume que los scripts de prueba se ejecutan desde la carpeta /pruebas
BASE_DIR=$(realpath ../)

export PATH_INSTRUCCIONES="${BASE_DIR}/memoria/script-pruebas/"
export PATH_DUMP="${BASE_DIR}/dumps/"
export PATH_SWAPFILE="${BASE_DIR}/swap/swapfile.bin"
export MEMORIA_PATH="${BASE_DIR}/memoria"
export KERNEL_PATH="${BASE_DIR}/kernel"
export CPU_PATH="${BASE_DIR}/cpu"
export IO_PATH="${BASE_DIR}/io"

# --- Nombres de los Binarios ---
export COMPILAR="./0_compile.sh"
export MEMORIA_BIN="../memoria/bin/memoria"
export KERNEL_BIN="../kernel/bin/kernel"
export CPU_BIN="../cpu/bin/cpu"
export IO_BIN="../io/bin/io"

# --- Nombres de los archivos de configuración ---
export MEMORIA_CONFIG_FILE="../memoria/memoria.config"
export KERNEL_CONFIG_FILE="../kernel/kernel.config"
export IO_CONFIG_FILE="../io/io.config"
# Los de CPU se generan dinámicamente
