---
tags: [terrain, riscos, bugs]
updated: 2026-12-05
---

# Problemas Conhecidos

Voltar: [[00 - Index]] · Ver: [[Ferramentas e Qualidade]] · [[Diário de Desenvolvimento]]

## ✅ App Qt compilado e testado
Compilado com Qt 6.12.1 + MinGW 15.1 em 2026-12-05; shaders sem warnings. Histórico em [[Diário de Desenvolvimento]].

## 🔴 Cenário ainda pouco bonito
Água pálida, verde desbotado, cristas uniformes ("lagartas"), facetas de perto. Detalhes em [[Diário de Desenvolvimento#Observações sobre o cenário (próxima fase)]].

## 🟡 Comportamento a observar
- Erosão deposita sedimento entre cordilheira e planalto próximos ("ponte").
- `mountainSpread` em células → resolução muda o visual ([[Plano de Refatoração#R1 — Independência de resolução]]).
- Pincéis de planalto/água precisam de tamanho grande (até 40 px).
- Atalhos do canvas (`G`, `N`) seguem ativos no modo primeira pessoa e regeneram o mundo.
- Chave "Live" sem bolinha de interruptor (limitação do stylesheet).
- App depende de Qt Svg: confirmar no CI.
- Quem já clonou antes fica com `external/libigl/` sobrando — pode apagar.

## 🟢 Ambiente
- ✅ Resolvido: crash dos testes por `libstdc++-6.dll` do Git for Windows no PATH → link estático dos testes ([[Decisões#D10 — Testes com runtime estático no MinGW]]).
- O `curl` do CMake na máquina de desenvolvimento falha no TLS ao baixar do GitHub → dependências via `GIT_REPOSITORY`.
- Warnings LF/CRLF no git → falta `.gitattributes` ([[Plano de Refatoração#R10 — Higiene do repositório]]).
