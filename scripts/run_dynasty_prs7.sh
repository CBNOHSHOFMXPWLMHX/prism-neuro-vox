#!/usr/bin/env bash
set -euo pipefail

mkdir -p gene_pool logs
LOG="logs/10_run_v750_dynasty_prs7.txt"
: > "$LOG"
rm -f gene_pool/map_elites_dynasty.bin gene_pool/drq_dynasty.bin

export RADV_PERFTEST=aco
export DRI_PRIME=1

run_step() {
    "$@" 2>&1 | tee /tmp/prism_prs7_step.log | tee -a "$LOG"
}

echo "=== 0. STRICT PURITY & SUBGROUP-ADAPTIVE CHECKS (v7.5.0) ===" | tee -a "$LOG"
PURITY=$( (grep -rnEw "goal_|asteroid|maze|drone|glyph|letter|digit|sphere|cube|color|red|green|blue|normal|curv|loophole|switch|phantom|stealth|trap|trickster|heist|key|vault|scanner|laser|alarm|vent|breaker" neuro/ include/prism_neuro.h include/prism_subcortex.h || true) | wc -l )
SG=$( (grep -rnE "Wave64|1u\s*<<\s*lane|gl_SubgroupSize\s*==\s*64" neuro/shaders/thalamus_route.comp neuro/shaders/subcortex_csr.comp neuro/shaders/system2_efe.comp || true) | wc -l )
echo "PURITY_HITS=$PURITY | SG_HITS=$SG" | tee -a "$LOG"
test "$PURITY" -eq 0 && test "$SG" -eq 0

echo "=== 1. O(1) MATE CHECK + NATIVE PRS7 LITTER (Matriarch_XX[B0+B1] x Explorer_XY[Heist]) ===" | tee -a "$LOG"
run_step ./build/prism-cli --check-mate gene_pool/matriarch_xx_subc.pnv gene_pool/explorer_xy_heist_gen2.pnv

HAVE_XX=0
HAVE_XY=0
for MSEED in 101 102 103 104 105 106 107 108 109 110; do
    if [ "$HAVE_XX" -eq 1 ] && [ "$HAVE_XY" -eq 1 ]; then break; fi
    run_step ./build/prism-cli --cartridge heist3d --steps 0 --world-stage 0 --seed 303 --meiosis-seed "$MSEED" \
      --load-brain gene_pool/explorer_xy_heist_gen2.pnv \
      --distill /tmp/prs7_gamete_${MSEED}.pseed --distill-keep 0.80
    GSEX=$(grep "Meiosis Gamete=" /tmp/prism_prs7_step.log | sed -n 's/.*Meiosis Gamete=\([XY]\)-sperm.*/\1/p' | tail -n 1 || echo "X")
    if [ "$GSEX" = "X" ] && [ "$HAVE_XX" -eq 0 ]; then
        HAVE_XX=1
        run_step ./build/prism-cli --cartridge heist3d --steps 6144 --max 600 --world-stage 0 --seed "$MSEED" --eval-unseen --verify \
          --load-brain gene_pool/matriarch_xx_subc.pnv --implant /tmp/prs7_gamete_${MSEED}.pseed --gestate \
          --save-mother gene_pool/matriarch_xx_postbirth_prs7.pnv \
          --birth gene_pool/daughter_g1_prs7.pnv
    elif [ "$GSEX" = "Y" ] && [ "$HAVE_XY" -eq 0 ]; then
        HAVE_XY=1
        run_step ./build/prism-cli --cartridge heist3d --steps 6144 --max 600 --world-stage 0 --seed "$MSEED" --eval-unseen --verify \
          --load-brain gene_pool/matriarch_xx_subc.pnv --implant /tmp/prs7_gamete_${MSEED}.pseed --gestate \
          --save-mother gene_pool/matriarch_xx_postbirth_prs7.pnv \
          --birth gene_pool/son_g1_prs7.pnv
    fi
done

echo "=== 2. MATRIARCH POST-BIRTH PURE SUBCORTEX REGRESSION (MUST BE 0 BRICKS + BIT-EXACT!) ===" | tee -a "$LOG"
run_step ./build/prism-cli --cartridge maze3d  --steps 0 --world-stage 2 --seed 303 --eval-unseen --load-brain gene_pool/matriarch_xx_postbirth_prs7.pnv
run_step ./build/prism-cli --cartridge chase3d --steps 0 --world-stage 2 --seed 303 --eval-unseen --load-brain gene_pool/matriarch_xx_postbirth_prs7.pnv

echo "=== 3. GEN-1 NEWBORN TRIPLE-WORLD ZERO-SHOT AUDIT (Age=0: Maze3D + Chase3D + Heist3D!) ===" | tee -a "$LOG"
run_step ./build/prism-cli --cartridge maze3d  --steps 0 --world-stage 2 --seed 303 --eval-unseen --load-brain gene_pool/daughter_g1_prs7.pnv
run_step ./build/prism-cli --cartridge chase3d --steps 0 --world-stage 2 --seed 303 --eval-unseen --load-brain gene_pool/daughter_g1_prs7.pnv
run_step ./build/prism-cli --cartridge heist3d --steps 0 --world-stage 0 --seed 303 --eval-unseen --verify --load-brain gene_pool/daughter_g1_prs7.pnv

echo "=== 4. MULTI-WORLD MAP-ELITES & DRQ SWEEP (Son_G1->Loophole3D, Daughter_G1->Discovery3D) ===" | tee -a "$LOG"
run_step ./build/prism-cli --cartridge loophole3d --steps 6144 --max 600 --world-stage 0 --seed 404 --eval-unseen --verify \
  --load-brain gene_pool/son_g1_prs7.pnv \
  --save-brain gene_pool/son_g1_loophole_prs7.pnv \
  --drq-archive gene_pool/drq_dynasty.bin \
  --map-elites  gene_pool/map_elites_dynasty.bin --social-norm 5

run_step ./build/prism-cli --cartridge discovery3d --steps 6144 --max 600 --world-stage 2 --seed 505 --eval-unseen --verify \
  --load-brain gene_pool/daughter_g1_prs7.pnv \
  --save-brain gene_pool/daughter_g1_disc_prs7.pnv \
  --drq-archive gene_pool/drq_dynasty.bin \
  --map-elites  gene_pool/map_elites_dynasty.bin --social-norm 5

echo "=== 5. GEN-2 SUCCESSION: Daughter_G1(XX) x Son_G1(XY) -> ZERO-LOBOTOMY + GRANDCHILD_G2 ===" | tee -a "$LOG"
run_step ./build/prism-cli --check-mate gene_pool/daughter_g1_disc_prs7.pnv gene_pool/son_g1_loophole_prs7.pnv || true
run_step ./build/prism-cli --cartridge loophole3d --steps 0 --world-stage 0 --seed 404 --meiosis-seed 777 \
  --load-brain gene_pool/son_g1_loophole_prs7.pnv \
  --distill gene_pool/son_g1_gamete.pseed --distill-keep 0.80

run_step ./build/prism-cli --cartridge heist3d --steps 6144 --max 650 --world-stage 0 --seed 606 --eval-unseen --verify \
  --load-brain gene_pool/daughter_g1_disc_prs7.pnv \
  --implant gene_pool/son_g1_gamete.pseed --gestate \
  --save-mother gene_pool/daughter_mother_prs7.pnv \
  --birth gene_pool/grandchild_g2_prs7.pnv \
  --drq-archive gene_pool/drq_dynasty.bin \
  --map-elites  gene_pool/map_elites_dynasty.bin

echo "=== 6. BIT-EXACT ZERO-LOBOTOMY AUDIT (Daughter-Mother) + GRANDCHILD_G2 OMNI-AUDIT ===" | tee -a "$LOG"
run_step ./build/prism-cli --cartridge discovery3d --steps 0 --world-stage 2 --seed 505 --eval-unseen --load-brain gene_pool/daughter_g1_disc_prs7.pnv
run_step ./build/prism-cli --cartridge discovery3d --steps 0 --world-stage 2 --seed 505 --eval-unseen --load-brain gene_pool/daughter_mother_prs7.pnv
run_step ./build/prism-cli --cartridge maze3d      --steps 0 --world-stage 2 --seed 303 --eval-unseen --load-brain gene_pool/grandchild_g2_prs7.pnv
run_step ./build/prism-cli --cartridge chase3d     --steps 0 --world-stage 2 --seed 303 --eval-unseen --load-brain gene_pool/grandchild_g2_prs7.pnv
run_step ./build/prism-cli --cartridge heist3d     --steps 0 --world-stage 0 --seed 303 --eval-unseen --verify --load-brain gene_pool/grandchild_g2_prs7.pnv

rm -f /tmp/prism_prs7_step.log /tmp/prs7_gamete_*.pseed
echo "=== PRISM v7.5.0 NATIVE PRS7 DYNASTY COMPLETE ===" | tee -a "$LOG"
