# Guitar Studio v0.3.3 — Worship PAD por WAV

O motor de PAD foi trocado por um **reprodutor de samples WAV stereo**. Este ZIP inclui 24 loops DEMONSTRATIVOS ORIGINAIS (12 tons maiores e 12 menores) gerados especificamente para este projeto. **Nao sao trechos nem copia do video do YouTube**, cujo audio nao foi acessivel para analise.

## Instalar / compilar

Extraia tudo mantendo as pastas. Abra PowerShell na pasta do projeto:

```powershell
Set-ExecutionPolicy -Scope Process Bypass
.\Compilar-GuitarStudio.ps1
.\Executar-GuitarStudio.ps1
```

## Usar

1. LIGAR AUDIO; mantenha MONITOR GUITARRA: OFF para ouvir apenas o PAD.
2. Role ate o PAD, escolha tom e modo maior/menor, coloque volume em 0.20 e clique PLAY PAD.
3. Se ouvir ruido mesmo com guitarra OFF e PAD OFF, investigue driver, entrada/saida ou faixas gravadas (o som nao vem dos samples).
4. O PAD possui ataque e release suave e toca em loop infinito; trocas de tom usam crossfade de dois segundos.

## Substituir pelos seus proprios PADs profissionais

A pasta **pads** precisa ficar ao lado do executavel. Os arquivos devem ser **WAV PCM** stereo ou mono, com nomes exatos:

- `C_major.wav`, `Cs_major.wav`, `D_major.wav`, `Ds_major.wav`, `E_major.wav`, `F_major.wav`, `Fs_major.wav`, `G_major.wav`, `Gs_major.wav`, `A_major.wav`, `As_major.wav`, `B_major.wav`
- Repetir os mesmos nomes com `_minor.wav`.

**Cs** significa C sustenido; **Ds**, D sustenido; **Fs**, F sustenido; **Gs**, G sustenido; **As**, A sustenido. A leitura ocorre na inicializacao: para substituir um arquivo WAV, feche o programa, troque o WAV e reabra. O player aceita arquivos ate 120 s. Para loops mais longos, memoria usada sera maior. As versoes do ZIP incluem amostras originais livres para usar no projeto, sem copiar audio de terceiros. Para timbre de referencia exato, use somente arquivos externos que voce tenha autorizacao para distribuir.

## Distribuicao

```powershell
.\Gerar-Distribuicao.ps1 -NaoCompilar
```

O pacote em `dist` contem o .exe e a pasta pads. **Nao distribua apenas o EXE** sem a pasta `pads`, pois o PAD ficara silencioso.

## Limites

O projeto ainda precisa ser compilado/testado em Windows 11 e em sua placa de som. Grava duas pistas mono; o PAD stereo sera ouvido em stereo, mas nas gravacoes usa soma mono. O JUCE e sua licenca precisam ser revisados antes da distribuicao comercial.
