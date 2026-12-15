#!/usr/bin/env bash
set -euo pipefail

COLONY="eco_colony"
mkdir -p "$COLONY/brains" logs
LOG="${LOG_FILE:-logs/27_run_v811_traditions.txt}"
: > "$LOG"
rm -f "$COLONY/world.bin" "$COLONY"/mating_*.tsv "$COLONY/seat_ep2.tsv"

EPOCH_SEC="${EPOCH_SEC:-600}"

export RADV_PERFTEST=aco
export DRI_PRIME=1

echo "=== 0. STRICT PURITY & SUBGROUP CHECKS (v8.1.1 TRADITIONS) ===" | tee -a "$LOG"
PURITY=$( (grep -rnEw "goal_|asteroid|maze|drone|glyph|letter|digit|sphere|cube|color|red|green|blue|normal|curv|loophole|switch|phantom|stealth|trap|trickster|heist|key|vault|scanner|laser|alarm|vent|breaker" neuro/ include/prism_neuro.h include/prism_subcortex.h include/prism_executive.h || true) | wc -l )
SG=$( (grep -rnE "Wave64|1u\s*<<\s*lane|gl_SubgroupSize\s*==\s*64" neuro/shaders/thalamus_route.comp neuro/shaders/subcortex_csr.comp neuro/shaders/system2_efe.comp neuro/shaders/neocortex_pack.comp neuro/shaders/neocortex_eyes_dense.comp neuro/shaders/neocortex_step_dense.comp neuro/shaders/neocortex_learn_dense.comp || true) | wc -l )
echo "PURITY_HITS=$PURITY | SG_HITS=$SG" | tee -a "$LOG"
test "$PURITY" -eq 0 && test "$SG" -eq 0

cat << 'EOF' > "$COLONY/founding_sources.tsv"
0	0	1	gene_pool/daughter_g1_disc_prs7.pnv
1	1	1	gene_pool/v8_champ_loophole_xy.pnv
2	0	0	gene_pool/v8_champ_disc_xx.pnv
3	1	0	gene_pool/son_g1_loophole_prs7.pnv
4	0	0	gene_pool/v8_champ_g2_xx.pnv
5	1	0	gene_pool/son_g1_prs7.pnv
6	0	0	gene_pool/v805_sovereign_g3.pnv
7	1	0	gene_pool/v8_champ_loophole_xy.pnv
8	0	0	gene_pool/daughter_g1_prs7.pnv
9	1	0	gene_pool/son_g1_loophole_prs7.pnv
10	0	0	gene_pool/grandchild_g2_v804.pnv
11	1	0	gene_pool/son_g1_prs7.pnv
12	0	0	gene_pool/v805_sovereign_g3.pnv
13	1	0	gene_pool/v8_champ_loophole_xy.pnv
14	0	0	gene_pool/v8_champ_g2_xx.pnv
15	1	0	gene_pool/son_g1_loophole_prs7.pnv
EOF

: > "$COLONY/founding_roster.tsv"
while IFS=$'\t' read -r sl sx el src; do
    cp "$src" "$COLONY/brains/slot_${sl}.pnv"
    printf "%s\t%s\t%s\t%s/brains/slot_%s.pnv\n" "$sl" "$sx" "$el" "$COLONY" "$sl" >> "$COLONY/founding_roster.tsv"
done < "$COLONY/founding_sources.tsv"

echo "=== EPOCH 0: ERA 0 — LATENT GENESIS (0 PLACED GOALS! Real ${EPOCH_SEC}s Epoch!) ===" | tee -a "$LOG"
./build/prism-cli --cartridge eco3d --steps 500000 --epoch-sec "$EPOCH_SEC" --seed 101 \
  --load-brain "$COLONY/brains/slot_0.pnv" \
  --eco-world "$COLONY/world.bin" --eco-init-roster "$COLONY/founding_roster.tsv" \
  --eco-era 0 --wish-manifest --eco-mating-out "$COLONY/mating_ep0.tsv" 2>&1 | tee -a "$LOG"

echo "=== EPOCH 1: ERA 1 — FIRST BOUNTY (Food + Elders + Night Shelter + Live XX x XY Sex, ${EPOCH_SEC}s!) ===" | tee -a "$LOG"
./build/prism-cli --cartridge eco3d --steps 500000 --epoch-sec "$EPOCH_SEC" --seed 202 \
  --load-brain "$COLONY/brains/slot_0.pnv" \
  --eco-world "$COLONY/world.bin" \
  --eco-era 1 --wish-manifest --eco-mating-out "$COLONY/mating_ep1.tsv" 2>&1 | tee -a "$LOG"

echo "=== INTER-EPOCH PRS7 REPRODUCTION: MEIOSIS -> GESTATION -> ZERO-LOBOTOMY MOTHER -> BIRTH ===" | tee -a "$LOG"
BORN=0
MATING_SRC=""
if [ -s "$COLONY/mating_ep1.tsv" ]; then
    MATING_SRC="$COLONY/mating_ep1.tsv"
elif [ -s "$COLONY/mating_ep0.tsv" ]; then
    MATING_SRC="$COLONY/mating_ep0.tsv"
fi
: > "$COLONY/seat_ep2.tsv"
if [ -n "$MATING_SRC" ]; then
    while IFS=$'\t' read -r mom_pnv dad_pnv mom_sl dad_sl; do
        if [ "$BORN" -ge 4 ]; then break; fi
        MSEED=$((900 + BORN))
        echo "  >>> Pair #$BORN: Mom(Slot $mom_sl) x Dad(Slot $dad_sl)" | tee -a "$LOG"
        ./build/prism-cli --cartridge heist3d --steps 0 --world-stage 0 --seed 303 --meiosis-seed "$MSEED" \
          --load-brain "$dad_pnv" --distill "$COLONY/gamete_${BORN}.pseed" --distill-keep 0.80 2>&1 | tee -a "$LOG"
        ./build/prism-cli --cartridge heist3d --steps 2048 --max 720 --world-stage 0 --seed "$MSEED" --quiet-csv \
          --load-brain "$mom_pnv" --implant "$COLONY/gamete_${BORN}.pseed" --gestate \
          --save-mother "$mom_pnv" \
          --birth "$COLONY/brains/child_ep2_${BORN}.pnv" 2>&1 | tee -a "$LOG"
        printf "%s/brains/child_ep2_%s.pnv\t%s\t%s\n" "$COLONY" "$BORN" "$mom_sl" "$dad_sl" >> "$COLONY/seat_ep2.tsv"
        BORN=$((BORN + 1))
    done < "$MATING_SRC"
fi
echo "Total PRS7 Children Born & Seated for Epoch 2: $BORN" | tee -a "$LOG"

echo "=== EPOCH 2: ERA 2 — TRADITIONS (Newborns Seated + Hearths + Building + Cooking + Last Will, ${EPOCH_SEC}s!) ===" | tee -a "$LOG"
./build/prism-cli --cartridge eco3d --steps 500000 --epoch-sec "$EPOCH_SEC" --seed 303 \
  --load-brain "$COLONY/brains/slot_0.pnv" \
  --eco-world "$COLONY/world.bin" --eco-era 2 --wish-manifest \
  --eco-seat-list "$COLONY/seat_ep2.tsv" \
  --eco-mating-out "$COLONY/mating_ep2.tsv" 2>&1 | tee -a "$LOG"

echo "=== PRISM v8.1.1 TRADITIONS COMPLETE ===" | tee -a "$LOG"
