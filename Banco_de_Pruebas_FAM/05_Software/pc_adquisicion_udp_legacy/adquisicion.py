import socket
import threading
import csv
from datetime import datetime

ESP_IP = "192.168.4.1"
UDP_PORT = 12345

sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
sock.bind(("0.0.0.0", UDP_PORT))

filename = "telemetria_empuje_banco.csv"
file = open(filename, mode="w", newline="")
writer = csv.writer(file)
writer.writerow(["Timestamp_PC", "Tiempo_ESP_ms", "C1_kg", "C2_kg", "C3_kg", "Total_kg", "Empuje_N"])

def recibir_datos():
    """Hilo encargado de escuchar textos y datos provenientes de la ESP32."""
    while True:
        try:
            data, addr = sock.recvfrom(1024)
            mensaje = data.decode('utf-8', errors='ignore')
            
            partes = mensaje.strip().split(",")
            # Si el paquete es de telemetria (6 datos numéricos)
            if len(partes) == 6:
                t_esp, c1, c2, c3, total_kg, empuje_n = partes
                t_pc = datetime.now().strftime("%H:%M:%S.%f")[:-3]
                writer.writerow([t_pc, t_esp, c1, c2, c3, total_kg, empuje_n])
                file.flush()
                print(f"[{t_pc}] t:{t_esp}ms | Total:{total_kg}kg | Empuje:{empuje_n} N")
            else:
                # Si es un texto (menú, confirmaciones, estado)
                print(mensaje, end="")
        except Exception:
            break

# Iniciar el hilo receptor en segundo plano
hilo_recibir = threading.Thread(target=recibir_datos, daemon=True)
hilo_recibir.start()

print("Consola de control conectada. Presiona ENTER para solicitar el menú...")

try:
    while True:
        # Permite al usuario escribir comandos desde la terminal de Python
        cmd = input()
        sock.sendto(cmd.encode('utf-8'), (ESP_IP, UDP_PORT))
except KeyboardInterrupt:
    print("\nDesconectando...")
finally:
    file.close()
    sock.close()