# Bully-NX V0.109 — teste de inicialização ARM32

**Não é uma versão jogável.** Este NRO contém o carregador e o código de inicialização nativa real. O objetivo é verificar as etapas no console e obter os logs. A implementação ainda não chama o fluxo completo de atividade Android nem inicia a gameplay. Pode encerrar após a inicialização ou apresentar erro. Não é um emulador nem contém arquivos comerciais.

## Instalação
1. Extraia o ZIP na raiz do cartão SD.
2. Coloque o APK original da cópia que você forneceu em /switch/Bully-NX/ (pode chamar game.apk).
3. Extraia os seus dois arquivos OBB das cinco partes RAR e coloque-os em /switch/Bully-NX/obb/:
   - main.11.com.rockstargames.bully.obb
   - patch.11.com.rockstargames.bully.obb
4. Abra Bully-NX.nro com um carregador compatível com NRO AArch32, como o modo 32 bits do sphaira/hbl32. Não use o HBL AArch64 convencional. Use modo título, não applet.
5. A primeira abertura lê e verifica os OBBs inteiros e extrai as bibliotecas no cartão. A barra mostra a leitura real de ambos os OBBs. Se parar, anote a porcentagem e envie o log. O projeto não altera o APK nem os OBBs originais.
6. Se encerrar ou falhar, envie /switch/Bully-NX/debug.log e debug.prev.log (se existir). Anote o erro visível. Não envie APKs ou OBBs novamente.

Não há FPS medido, nem garantia de menu. Faça backup dos saves antes de testar. O ZIP inclui somente código do port compilado e instruções, sem APK ou OBB.
