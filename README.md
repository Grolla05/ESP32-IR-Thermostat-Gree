<!-- ESQUELETO: reescrever seguindo a organização, estilo e linguagem de https://github.com/Grolla05/OhmFlow -->
# <Nome do Projeto>

![CI](https://github.com/Grolla05/ESP32-IR-Thermostat-Gree/actions/workflows/ci.yml/badge.svg)

> <Uma frase: o que faz e qual recurso nativo do ESP32 explora.>

## Sobre
## Funcionalidades
## Hardware
| Componente | Qtd | Função |
|---|---|---|

## Esquemático
Arquivo LTspice: `Esquemático/ir_thermostat_gree.asc`.

## Ligações
| ESP32 | Componente |
|---|---|

## Firmware
- Bibliotecas e versões: ver `sketch_ir_thermostat_gree/sketch.yaml`.
- Credenciais: copie `secrets_example.h` para `secrets.h`.

## Testes
Testes automatizados da lógica rodam no PC, sem placa:

```bash
make -C tests            # Linux / macOS / CI
mingw32-make -C tests    # Windows (MSYS2 UCRT64)
```

O CI (GitHub Actions) roda a suíte e compila o firmware para ESP32 em todo push e pull request.

## Status
- [x] Firmware, testes automatizados, esquemático e documentação
- [ ] Montagem do circuito com base no esquemático LTspice
- [ ] Teste manual na placa

## Autor
Felipe Grolla
