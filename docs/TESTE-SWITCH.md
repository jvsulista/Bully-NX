# Bully-NX V0.120 — teste da entrada original HAL
A V0.118 superou PreLoadGame no hardware. A V0.120 chama ActivityWrapper.main original e despacha os callbacks solicitados pela engine; não pula Social Club nem simula login. Esta é uma compilação de qualificação, não gameplay confirmada. A interface Android ainda está incompleta.
Substitua somente /switch/Bully-NX/Bully-NX.nro e preserve APK/OBBs. Envie debug.log e debug.prev.log, especialmente [hal] entering ActivityWrapper.main, [hal] original ActivityWrapper.main returned, [hal-loop] e métodos JNI ausentes. Não confunda callbacks HAL com FPS de gameplay. Capa personalizada pendente.

A V0.120 corrige a leitura de XML/JSON originais e a fila de callbacks. Procure [hal-file], [hal-context] local heap budget e eventuais métodos andScreen/andView ausentes. Ainda não é gameplay confirmada.
