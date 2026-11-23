### Bluetooth: evaluación

- **Nativo (sockets Bluetooth propios): no es práctico ahora.**
  - Android: RFCOMM/L2CAP solo existen en Java (`BluetoothSocket`); la app es `NativeActivity` sin código Java (`hasCode=false`), así que habría que añadir JNI, permisos en tiempo de ejecución (`BLUETOOTH_CONNECT`/`BLUETOOTH_SCAN`, Android 12+) y emparejamiento.
  - Mac: `IOBluetooth` (Objective-C), un transporte distinto del UDP; además macOS no deja hacer de servidor L2CAP CoC con libertad.
  - El protocolo del motor (netchan, fragmentos, snapshots) va sobre datagramas; sobre RFCOMM (flujo) habría que enmarcar paquetes. Es una capa nueva bajo `Sys_SendPacket`/`Sys_GetPacket`, y a cambio se gana poco.
  - El ancho de banda no es el problema: son 1-3 KB/s de bajada y ~1,3 KB/s de subida por jugador. La latencia de BT clásico (20-50 ms) también serviría.
- **Bluetooth que ya funciona sin código: anclaje de red por Bluetooth (PAN).**
  - Android puede compartir conexión por Bluetooth: los equipos emparejados reciben una IP privada (192.168.44.x) y forman una red local.
  - En esa red el cooperativo LAN funciona tal cual: el sondeo va por la interfaz PAN porque `H11_SendDiscovery` envía por cada interfaz privada.
  - El Mac puede unirse a un PAN como cliente.
  - **Sin probar** (hacen falta dos dispositivos con BT).
- **Wi-Fi Direct (Android↔Android):** crea un grupo con IPs 192.168.49.x, que también es LAN para este código. Formar el grupo necesita `WifiP2pManager` (Java/JNI). El Mac no tiene Wi-Fi Direct.
- **Punto de acceso del móvil:** es LAN. Funciona sin código.
- **Recomendación:** dejar Bluetooth nativo como siguiente paso solo si el PAN no basta. Antes, probar el PAN BT y el punto de acceso con el Fold.
