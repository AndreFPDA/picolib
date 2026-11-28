# Controle de LEDs entre dois Picos via Bluetooth

Este exemplo liga um **Pico W** ou **Pico 2 W** cliente a outro Pico W ou
Pico 2 W servidor usando Bluetooth Low Energy (BLE). Não usa Wi-Fi, TCP,
roteador ou credenciais de rede. Cada placa mantém sua conexão USB serial para
comandos e diagnóstico.

Um comando na serial altera o LED integrado da placa local e envia o estado
para a outra placa. Comandos recebidos por Bluetooth não são repetidos como
novos comandos, evitando loops. Os LEDs começam apagados.

## Compilação

Instale o Pico SDK 2.0 ou posterior, com os submódulos BTstack, CYW43 e
TinyUSB inicializados, CMake, Python 3 e o compilador ARM. A partir da raiz
do repositório:

```bash
export PICO_SDK_PATH="$HOME/pico/pico-sdk"

# Para Pico 2 W: servidor e cliente
cmake -S exemples/bluetooth_client_pico_server_pico/pico_server/src \
  -B exemples/bluetooth_client_pico_server_pico/pico_server/src/build_pico2w \
  -DPICO_BOARD=pico2_w
cmake --build exemples/bluetooth_client_pico_server_pico/pico_server/src/build_pico2w -j4

cmake -S exemples/bluetooth_client_pico_server_pico/pico_client/src \
  -B exemples/bluetooth_client_pico_server_pico/pico_client/src/build_pico2w \
  -DPICO_BOARD=pico2_w
cmake --build exemples/bluetooth_client_pico_server_pico/pico_client/src/build_pico2w -j4
```

Para Pico W, execute os mesmos comandos substituindo `pico2_w` por `pico_w`
e `build_pico2w` por `build_picow`. Compile separadamente para cada modelo:
as duas placas não precisam ser do mesmo modelo.

Os arquivos gerados são `bluetooth_peer_server.uf2` e
`bluetooth_peer_client.uf2` nos respectivos diretórios de compilação. Em cada
placa, mantenha BOOTSEL pressionado ao conectá-la por USB e copie o UF2
correspondente para a unidade exibida.

## Utilização e diagnóstico

1. Grave o servidor em uma placa e o cliente na outra. Ligue as duas e abra
   suas portas USB seriais no PC, por exemplo com dois monitores configurados
   para **115200 baud** e fim de linha **LF ou CRLF**.
2. O servidor anuncia `Pico LED Server`; o cliente o procura e conecta
   automaticamente. No servidor, procure `Bluetooth client connected` e
   `Bluetooth client ready`. No cliente, procure `Bluetooth connected` e
   `Bluetooth peer ready`. As mensagens iniciais podem aparecer antes de o
   monitor abrir.
3. Envie `ON`, `OFF` ou `TOGGLE` por qualquer uma das portas USB. Ambas as
   placas devem exibir a alteração e os LEDs devem acompanhar o estado. Também
   são aceitos `LED ON`, `LED OFF` e `LED TOGGLE`, sem distinção entre
   maiúsculas/minúsculas.
4. Envie `??` para identificar a placa (`I'm CLIENT` ou `I'm SERVER`).
   Envie `rc` na serial do **cliente** para solicitar reconexão.
5. Para testar a recuperação, desligue uma placa, altere o LED pela serial
   da outra e ligue novamente. Observe a conexão e a sincronização nos
   monitores.

O cliente tenta novamente após falhas e desconexões; o servidor volta a
anunciar. O último estado definido pela serial fica pendente enquanto não
há conexão. Na primeira conexão, se o cliente não tiver comando pendente,
adota o estado atual do servidor; caso contrário, envia o seu próprio estado.
Após uma desconexão, o cliente coloca seu estado atual na fila: se ambas as
placas forem alteradas enquanto desconectadas, **o estado do cliente prevalece
na reconexão**. Alterações rápidas podem ser agrupadas no último estado;
não é uma fila de todos os comandos. Para evitar disputas, aguarde a
sincronização antes de comandar as duas placas simultaneamente.

## Bluetooth e segurança

O servidor anuncia o serviço GATT `8E12A001-61E4-4B93-8F8C-5E98592D2377`.
O cliente descobre sua característica de escrita
`8E12A002-61E4-4B93-8F8C-5E98592D2377` e se inscreve nas notificações de
`8E12A003-61E4-4B93-8F8C-5E98592D2377`. O protocolo interno usa um byte:
`0` para apagado, `1` para aceso e `2` para solicitar sincronização inicial.
O servidor responde com o estado atual. Há um cliente BLE por servidor.

Este serviço é específico deste exemplo, não uma porta serial Bluetooth nem o
Nordic UART Service do exemplo `bluetooth_uart`. Ele não autentica nem exige
criptografia: um dispositivo próximo pode conectar e controlar o LED, e o
cliente pode escolher qualquer servidor que anuncie esse UUID. Use somente
em ambiente confiável e mantenha apenas um servidor desse exemplo por perto.
Notificações BLE não confirmam que a aplicação remota recebeu o estado; uma
perda de conexão pode exigir a sincronização de reconexão.

## Testes locais

O teste abaixo verifica os comandos USB e o gerenciamento do último estado
pendente no computador, sem precisar de placa:

```bash
cd exemples/bluetooth_client_pico_server_pico
cc -std=c11 -Wall -Wextra -Werror -Itests/stubs -I. \
  led_app.c tests/led_app_test.c -o /tmp/pico-ble-led-test
/tmp/pico-ble-led-test
```

Para validar a comunicação Bluetooth, a reconexão e os LEDs físicos são
necessárias duas placas.
