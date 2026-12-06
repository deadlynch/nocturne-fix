#!/bin/bash
# Referência em ffmpeg da cadeia de src/fix/gunfx.h (usada para calibrar a versão em C).
# Uso: pasta com orig/*.WAV extraídos do .POD; gera novo-bf/. (45-DRY-0/SHOTGUN-COCK vêm da cadeia "mecânica", ver gunfx.h)
# Variante "BF": camadas de impacto grave (sweep 120->40 Hz sintetizado), estalo saturado, compressão
# e cauda longa de ambiente (IR sintética: slaps + ruído com decaimento ~2,4 s). Saída mono 16-bit 48 kHz.
W=$(dirname "$0"); cd "$W"; mkdir -p tmp novo-bf
SR=48000
# IR de ambiente: ruído rosa com decaimento exponencial, abafado (distância), + reflexões em 0,11/0,24/0,47 s
ffmpeg -v error -y -f lavfi -i "anoisesrc=d=3:c=pink:r=$SR:a=1:s=7" -af "aeval=val(0)*exp(-t*2.0)*gt(t\,0.035):c=same,lowpass=f=2200,lowpass=f=4000,highpass=f=60" -c:a pcm_f32le tmp/ir-ruido.wav
ffmpeg -v error -y -f lavfi -i "aevalsrc=exprs=if(eq(n\,5280)\,0.5\,0)+if(eq(n\,11520)\,0.3\,0)+if(eq(n\,22560)\,0.18\,0):d=3:s=$SR" -i tmp/ir-ruido.wav -filter_complex "[1]volume=1.6[r];[0][r]amix=inputs=2:normalize=0" -c:a pcm_f32le tmp/ir.wav
# impacto grave: sweep 120->40 Hz, decaimento ~70 ms
ffmpeg -v error -y -f lavfi -i "aevalsrc=exprs=sin(2*PI*(40*t+(80/30)*(1-exp(-30*t))))*exp(-t*14)*min(1\,t*400):d=0.45:s=$SR" -c:a pcm_f32le tmp/thump.wav
rms(){ ffmpeg -hide_banner -i "$1" -af astats=metadata=0:measure_overall=RMS_level -f null - 2>&1 | awk "/RMS level dB/{v=\$NF} END{print v}"; }
CORPO="aresample=$SR:resampler=soxr:precision=28,highpass=f=25,equalizer=f=220:t=q:w=1:g=-3,equalizer=f=3000:t=q:w=1:g=4,equalizer=f=6500:t=q:w=1.2:g=3,aexciter=amount=3:drive=8:freq=5000,asoftclip=type=tanh:threshold=0.7:output=1,acompressor=threshold=0.12:ratio=4:attack=4:release=120:makeup=2"
for f in orig/*.WAV; do b=$(basename "$f")
  case $b in
    SHOTGUN-COCK*|45-DRY*) cp novo/$b novo-bf/$b; continue;;
    M-GUN1*) fc="[0]$CORPO,bass=g=6:f=80:w=0.8[o]"; ;;   # loop: sem cauda nem impacto (emendaria)
    L*-SHOT*) fc="[0]$CORPO,apad=pad_dur=2.2,asplit[a][b];[b][1]afir=dry=1:wet=1[c];[a][c]amix=inputs=2:weights=1 1.6:normalize=0[o]";;  # inimigos: cauda, sem impacto
    *) fc="[0]$CORPO,apad=pad_dur=2.6[d];[2]volume=0.55,apad=pad_dur=2.6[t];[d][t]amix=inputs=2:normalize=0:duration=first,asplit[a][b];[b][1]afir=dry=1:wet=1[c];[a][c]amix=inputs=2:weights=1 2.2:normalize=0[o]";;
  esac
  ffmpeg -v error -y -i "$f" -i tmp/ir.wav -i tmp/thump.wav -filter_complex "$fc" -map "[o]" -ac 1 -c:a pcm_f32le "tmp/$b" || { echo "falhou $b"; continue; }
  g=$(awk -v a="$(rms "$f")" -v b="$(rms "tmp/$b")" "BEGIN{print a-b+3}")   # +3 dB: mais denso que o original
  ffmpeg -v error -y -i "tmp/$b" -af "volume=${g}dB,alimiter=limit=0.966:attack=0.3:release=60:level=disabled,areverse,silenceremove=start_periods=1:start_threshold=-66dB,areverse,anull" -ac 1 -c:a pcm_s16le -map_metadata -1 -fflags +bitexact "novo-bf/$b"
done; [ -n "$KEEP" ] || rm -rf tmp
