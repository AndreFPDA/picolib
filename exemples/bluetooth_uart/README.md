# USB serial e Bluetooth LE UART

Exemplo para **Raspberry Pi Pico W** e **Pico 2 W**. Ele recebe comandos
pelo USB serial ou Bluetooth Low Energy (BLE), controla o LED integrado e
envia o resultado às duas interfaces. O LED começa apagado. Não é necessário
Wi-Fi.

O Bluetooth usa o serviço **Nordic UART Service (NUS)** sobre GATT, não o
Bluetooth clássico SPP/RFCOMM. Portanto, **não aparece automaticamente como
porta COM/tty serial Bluetooth**. Um monitor serial convencional só acessa
BLE se o outro projeto implementar um cliente GATT ou usar uma ponte externa
compatível com NUS. BLE permite usar PCs e celulares, inclusive iOS.

## Compilação e gravação

É necessário o Pico SDK 2.0 ou posterior, com os submódulos BTstack, CYW43 e
TinyUSB inicializados, CMake, Python 3 e o compilador ARM do Pico. Por exemplo:

```bash
cd ~/pico/pico-sdk
git submodule update --init --recursive
export PICO_SDK_PATH=~/pico/pico-sdk
cd /home/andre_araujo/projetos/picolib/exemples/bluetooth_uart/src

# Pico 2 W (padrão)
cmake -S . -B build_pico2w -DPICO_BOARD=pico2_w
cmake --build build_pico2w -j4

# Pico W
cmake -S . -B build_picow -DPICO_BOARD=pico_w
cmake --build build_picow -j4
```

Conecte a placa ao USB mantendo BOOTSEL pressionado e copie o arquivo
`build_pico2w/bluetooth_uart.uf2` ou `build_picow/bluetooth_uart.uf2` para a
unidade USB exibida. Use diretórios de compilação separados para cada placa.

## Teste

1. Abra a porta USB CDC do Pico em um monitor serial (115200 baud) e configure
   o envio de fim de linha como **LF**, **CR** ou **CRLF**.
2. No celular, use um aplicativo de terminal **BLE/Nordic UART**; no PC, use
   um cliente que suporte BLE GATT e NUS. Procure `Pico BLE UART` dentro do
   aplicativo e conecte. Pode ser necessário conceder permissões de Bluetooth
   e localização ao aplicativo. Ative notificações na característica TX se o
   aplicativo não fizer isso automaticamente.
3. Envie `ON` e `OFF`, sempre com fim de linha, por qualquer uma das
   interfaces. `ON` acende e `OFF` apaga o LED. Cada comando válido produz,
   respectivamente, `LED ON` ou `LED OFF` no USB e uma notificação BLE quando
   há cliente inscrito.
4. Experimente enviar pelo USB e observar o celular, e depois enviar pelo BLE
   e observar o USB. Ao desconectar o BLE, a placa volta a anunciar.

O dispositivo aceita um cliente BLE por vez. Não há autenticação, pareamento
obrigatório ou criptografia configurada; qualquer cliente próximo pode enviar
comandos. Use o exemplo apenas em ambiente confiável.

## Contrato para integrar ao outro monitor

| Item | Valor |
|---|---|
| Nome anunciado | `Pico BLE UART` |
| Serviço NUS | `6E400001-B5A3-F393-E0A9-E50E24DCCA9E` |
| RX do Pico (cliente escreve) | `6E400002-B5A3-F393-E0A9-E50E24DCCA9E`, Write ou Write Without Response |
| TX do Pico (cliente recebe) | `6E400003-B5A3-F393-E0A9-E50E24DCCA9E`, Notify |

No outro projeto, faça a descoberta BLE, conecte ao dispositivo, descubra o
serviço e **inscreva-se nas notificações TX antes de enviar comandos**.
Escreva os bytes ASCII `ON\n` ou `OFF\n` na característica RX. Exiba os
bytes recebidos nas notificações TX no monitor; se trabalhar com linhas,
acumule os bytes até `\n`, pois pacotes BLE não devem ser tratados como
delimitadores de mensagem. O envio pode também ser dividido entre escritas.
Após uma desconexão, reconecte e refaça a inscrição.

O protocolo é sensível a maiúsculas: apenas `ON` e `OFF` são válidos, sem
espaços. CR e LF terminam uma linha; linhas vazias são ignoradas, inclusive o
segundo caractere de CRLF. Cada interface mantém sua própria linha parcial.
Comandos inválidos são descartados e informados no USB, sem alterar o LED.
As respostas são ASCII `LED ON\n` e `LED OFF\n` no BLE; no USB, o SDK pode
converter LF para CRLF. Mensagens de diagnóstico também aparecem no USB.

As notificações BLE não são armazenadas enquanto não há inscrição e não são
confirmações de entrega pelo aplicativo. Há uma fila de 32 respostas para o
cliente inscrito: se ela encher, o comando ainda altera o LED e gera a resposta
USB, mas a resposta BLE é descartada e um erro é informado no USB. Respostas
pendentes são descartadas ao desativar notificações ou desconectar. Não há
sincronização automática do estado após reconectar; envie um comando para
definir e confirmar o estado desejado.

## Teste do parser no computador

```bash
cd /home/andre_araujo/projetos/picolib/exemples/bluetooth_uart
cc -std=c11 -Wall -Wextra -Werror src/command.c tests/command_test.c -o /tmp/pico-command-test
/tmp/pico-command-test
```
