#!/bin/bash
# Carga los nombres de los binarios desde la config compartida
source ./shared_config.sh

echo "[INFO] Deteniendo todos los módulos del TP..."
pkill -f "$MEMORIA_BIN"
pkill -f "$KERNEL_BIN"
pkill -f "$CPU_BIN"
pkill -f "$IO_BIN"
echo "[INFO] Limpieza completada."
