---
tags: [terrain, riscos, bugs]
updated: 2026-12-05
---

# Problemas Conhecidos

Voltar: [[00 - Index]] · Ver: [[Ferramentas e Qualidade]]

## 🔴 App Qt nunca compilado após as Fases 1–3
O ambiente onde foi desenvolvido não tinha Qt. Pontos de maior risco:
- `TerrainView.cpp`: uso de `QOpenGLExtraFunctions`, VAO em core profile, shaders GLSL 330 (só compilam em runtime).
- Qt6: `QOpenGLWidget` exige `Qt6::OpenGLWidgets` (já no CMake).
- `QButtonGroup::idClicked` exige Qt ≥ 5.15.
- `QThread::create` + `QMetaObject::invokeMethod(obj, lambda, ...)` exigem Qt ≥ 5.10.

## 🟡 Comportamento a observar
- Erosão deposita sedimento entre cordilheira e planalto próximos ("ponte").
- `mountainSpread` em células → resolução muda o visual ([[Plano de Refatoração#R1 — Independência de resolução]]).
- Pincéis de planalto/água precisam de tamanho grande (até 40 px).
- Quem já clonou antes fica com `external/libigl/` sobrando — pode apagar.

## 🟢 Ambiente
- ✅ Resolvido: crash dos testes por `libstdc++-6.dll` do Git for Windows no PATH → link estático dos testes ([[Decisões#D10 — Testes com runtime estático no MinGW]]).
- O `curl` do CMake na máquina de desenvolvimento falha no TLS ao baixar do GitHub → dependências via `GIT_REPOSITORY`.
- Warnings LF/CRLF no git → falta `.gitattributes` ([[Plano de Refatoração#R10 — Higiene do repositório]]).
