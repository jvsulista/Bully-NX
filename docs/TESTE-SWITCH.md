# Bully-NX V0.118 — teste de inicialização ARM32

Esta compilação é solicitada para verificar o progresso no console. Não é uma versão jogável: o código ainda termina intencionalmente após a preparação do HAL, antes da função main da engine.

Mantenha o APK e os OBBs já instalados. Substitua somente /switch/Bully-NX/Bully-NX.nro. Abra usando o mesmo carregador ARM32 e modo título utilizados no teste V0.108.

Após encerrar, envie debug.log e debug.prev.log da pasta do jogo. Procure:
- [nvutil] STORAGE_ROOT=...
- [activity-storage] FileGetArchiveName(...)
- [obb-alias] ...
- [activity] Fastman92 init wrapper=... saved original=... expected=...
- [activity] original init returned
- [activity] original PreLoadGame returned
- [hal-context] actual activity and application context available
- [bully-pad] (se a engine consultar controles)

Não interprete o encerramento após a preparação do HAL como sucesso de gameplay. Não há medição de 60 FPS. A capa personalizada ainda não foi integrada. O APK e os OBBs não são distribuídos neste artefato.
