#!/usr/bin/env bash
set -euo pipefail

mkdir -p gene_pool logs
LOG="logs/22_run_v804_production_sweep.txt"
: > "$LOG"
rm -f gene_pool/map_elites_v8.bin gene_pool/drq_v8.bin

export RADV_PERFTEST=aco
export DRI_PRIME=1

run_step() {
    "$@" 2>&1 | tee /tmp/prism_v8_step.log | tee -a "$LOG"
}

echo "=== 0. PURITY & SUBGROUP CHECKS (v8.0.4 GOLD) ===" | tee -a "$LOG"
PURITY=$( (grep -rnEw "goal_|asteroid|maze|drone|glyph|letter|digit|sphere|cube|color|red|green|blue|normal|curv|loophole|switch|phantom|stealth|trap|trickster|heist|key|vault|scanner|laser|alarm|vent|breaker" neuro/ include/prism_neuro.h include/prism_subcortex.h include/prism_executive.h || true) | wc -l )
SG=$( (grep -rnE "Wave64|1u\s*<<\s*lane|gl_SubgroupSize\s*==\s*64" neuro/shaders/thalamus_route.comp neuro/shaders/subcortex_csr.comp neuro/shaders/system2_efe.comp neuro/shaders/neocortex_pack.comp neuro/shaders/neocortex_eyes_dense.comp neuro/shaders/neocortex_step_dense.comp neuro/shaders/neocortex_learn_dense.comp || true) | wc -l )
echo "PURITY_HITS=$PURITY | SG_HITS=$SG" | tee -a "$LOG"
test "$PURITY" -eq 0 && test "$SG" -eq 0

echo "=== 1. LINEAGE A: APEX HEIST SPECIALIST (12288 steps, L6 Stern Judging, target > 17H!) ===" | tee -a "$LOG"
run_step ./build/prism-cli --cartridge heist3d --steps 12288 --max 480 --world-stage 0 --seed 303 --eval-unseen --verify --quiet-csv \
  --load-brain gene_pool/explorer_xy_heist_gen2.pnv \
  --save-brain gene_pool/v8_champ_heist_xy.pnv \
  --drq-archive gene_pool/drq_v8.bin \
  --map-elites  gene_pool/map_elites_v8.bin \
  --social-norm 5

echo "=== 2. LINEAGE B: HIGH-HYBRID TRICKSTER (Loophole3D 8192 steps, L3 Simple Standing) ===" | tee -a "$LOG"
run_step ./build/prism-cli --cartridge loophole3d --steps 8192 --max 700 --world-stage 0 --seed 404 --eval-unseen --verify --quiet-csv \
  --load-brain gene_pool/son_g1_loophole_prs7.pnv \
  --save-brain gene_pool/v8_champ_loophole_xy.pnv \
  --drq-archive gene_pool/drq_v8.bin \
  --map-elites  gene_pool/map_elites_v8.bin \
  --social-norm 2

echo "=== 3. LINEAGE C: PERCEPTUAL CLASSIFIER (Discovery3D Stage 2, 8192 steps, L6) ===" | tee -a "$LOG"
run_step ./build/prism-cli --cartridge discovery3d --steps 8192 --max 650 --world-stage 2 --seed 505 --eval-unseen --verify --quiet-csv \
  --load-brain gene_pool/daughter_g1_disc_prs7.pnv \
  --save-brain gene_pool/v8_champ_disc_xx.pnv \
  --drq-archive gene_pool/drq_v8.bin \
  --map-elites  gene_pool/map_elites_v8.bin \
  --social-norm 5

echo "=== 4. LINEAGE D: GEN-2 NDP EXPANSION (Heist3D 8192 steps, L8 Strict, max=750) ===" | tee -a "$LOG"
run_step ./build/prism-cli --cartridge heist3d --steps 8192 --max 750 --world-stage 0 --seed 707 --eval-unseen --verify --quiet-csv \
  --load-brain gene_pool/grandchild_g2_v804.pnv \
  --save-brain gene_pool/v8_champ_g2_xx.pnv \
  --drq-archive gene_pool/drq_v8.bin \
  --map-elites  gene_pool/map_elites_v8.bin \
  --social-norm 7

echo "=== 5. GEN-3 SOVEREIGN BIRTH: v8_champ_g2_xx (Gen2 XX) x v8_champ_loophole_xy (Gen1 XY) ===" | tee -a "$LOG"
run_step ./build/prism-cli --check-mate gene_pool/v8_champ_g2_xx.pnv gene_pool/v8_champ_loophole_xy.pnv || true
run_step ./build/prism-cli --cartridge loophole3d --steps 0 --world-stage 0 --seed 404 --meiosis-seed 888 \
  --load-brain gene_pool/v8_champ_loophole_xy.pnv \
  --distill gene_pool/v8_sire_gamete.pseed --distill-keep 0.80

run_step ./build/prism-cli --cartridge heist3d --steps 6144 --max 720 --world-stage 0 --seed 808 --eval-unseen --verify --quiet-csv \
  --load-brain gene_pool/v8_champ_g2_xx.pnv \
  --implant gene_pool/v8_sire_gamete.pseed --gestate \
  --save-mother gene_pool/v8_mother_g2_exact.pnv \
  --birth gene_pool/v8_sovereign_g3.pnv \
  --drq-archive gene_pool/drq_v8.bin \
  --map-elites  gene_pool/map_elites_v8.bin

echo "=== 6. BIT-EXACT ZERO-LOBOTOMY (Mother G2) + GEN-3 OMNI-AUDIT (Maze3D + Chase3D + Heist3D) ===" | tee -a "$LOG"
run_step ./build/prism-cli --cartridge heist3d --steps 0 --world-stage 0 --seed 303 --eval-unseen          --load-brain gene_pool/v8_champ_g2_xx.pnv
run_step ./build/prism-cli --cartridge heist3d --steps 0 --world-stage 0 --seed 303 --eval-unseen          --load-brain gene_pool/v8_mother_g2_exact.pnv
run_step ./build/prism-cli --cartridge maze3d  --steps 0 --world-stage 2 --seed 303 --eval-unseen          --load-brain gene_pool/v8_sovereign_g3.pnv
run_step ./build/prism-cli --cartridge chase3d --steps 0 --world-stage 2 --seed 303 --eval-unseen          --load-brain gene_pool/v8_sovereign_g3.pnv
run_step ./build/prism-cli --cartridge heist3d --steps 0 --world-stage 0 --seed 303 --eval-unseen --verify --load-brain gene_pool/v8_sovereign_g3.pnv

rm -f /tmp/prism_v8_step.log
echo "=== PRISM v8.0.4 PRODUCTION DYNASTY SWEEP COMPLETE ===" | tee -a "$LOG"
