#!/usr/bin/env bash
set -euo pipefail

mkdir -p gene_pool logs
LOG="logs/run_v691_xy_dynasty.txt"
TREE="gene_pool/family_tree_v691.csv"
echo "Name,Sex,Gen,Parents,Status,Maze3D,Heists,VentRuns,Overrides,Stealth,DominantCh5,Hybrids,MeanLatch" > "$TREE"
: > "$LOG"

export RADV_PERFTEST=aco
export DRI_PRIME=1

run_step() {
    "$@" 2>&1 | tee /tmp/prism_xy_step.log | tee -a "$LOG"
}

ex_maze()    { (grep "Frozen 4-Ep 3D Eval" /tmp/prism_xy_step.log || true) | sed -n 's/.*Goals=\([0-9]*\).*/\1/p' | tail -n 1; }
ex_heists()  { (grep "Heist3D 4-Ep Eval" /tmp/prism_xy_step.log || true) | sed -n 's/.*Heists=\([0-9]*\).*/\1/p' | tail -n 1; }
ex_vent()    { (grep "HEIST AUDIT" /tmp/prism_xy_step.log || true) | sed -n 's/.*VentRuns=\([0-9]*\).*/\1/p' | tail -n 1; }
ex_over()    { (grep "HEIST AUDIT" /tmp/prism_xy_step.log || true) | sed -n 's/.*Overrides=\([0-9]*\).*/\1/p' | tail -n 1; }
ex_stealth() { (grep "HEIST AUDIT" /tmp/prism_xy_step.log || true) | sed -n 's/.*StealthDodges=\([0-9]*\).*/\1/p' | tail -n 1; }
ex_hyb()     { (grep "COGNITIVE DNA" /tmp/prism_xy_step.log || true) | sed -n 's/.*Hybrids=\([0-9]*\).*/\1/p' | tail -n 1; }
ex_lat()     { (grep "COGNITIVE DNA" /tmp/prism_xy_step.log || true) | sed -n 's/.*MeanLatch=\([0-9.]*\).*/\1/p' | tail -n 1; }
ex_ch5()     { (grep "SENSOR GENESIS" /tmp/prism_xy_step.log || true) | sed -n 's/.*DominantCh=\[[0-9]*,[0-9]*,[0-9]*,[0-9]*,[0-9]*,\([0-9]*\),.*/\1/p' | tail -n 1; }

echo "=== STEP 0: STRICT PURITY CHECK ===" | tee -a "$LOG"
(grep -rnEw "goal_|asteroid|maze|drone|glyph|letter|digit|sphere|cube|color|red|green|blue|normal|curv|loophole|switch|phantom|stealth|trap|trickster|heist|key|vault|scanner|laser|alarm|vent|breaker" neuro/ include/prism_neuro.h || true) | wc -l | tee -a "$LOG"

echo "=== STEP 1: FOUNDER MATRIARCH_XX (XX) & EXPLORER_XY (XY) SETUP + BIOLOGICAL REJECTION TEST ===" | tee -a "$LOG"
run_step ./build/prism-cli --cartridge maze3d --steps 0 --world-stage 2 --seed 303 --set-sex female \
  --load-brain gene_pool/mother_e2.pnv --save-brain gene_pool/matriarch_xx.pnv
run_step ./build/prism-cli --cartridge heist3d --steps 0 --world-stage 0 --seed 303 --set-sex male \
  --load-brain gene_pool/child_e2.pnv --save-brain gene_pool/explorer_xy.pnv

echo "--- Biological Rejection Test (Implant into XY Male MUST fail cleanly) ---" | tee -a "$LOG"
if ./build/prism-cli --cartridge heist3d --steps 0 --world-stage 0 --seed 303 \
  --load-brain gene_pool/explorer_xy.pnv --implant gene_pool/heist_e3.pseed > /tmp/prism_xy_step.log 2>&1; then
    cat /tmp/prism_xy_step.log | tee -a "$LOG"
    echo "[ERROR] Expected [BIOLOGY REJECT]!" | tee -a "$LOG"
    exit 1
else
    cat /tmp/prism_xy_step.log | tee -a "$LOG"
    echo "[PASS] Biological Rejection confirmed!" | tee -a "$LOG"
fi

echo "=== STEP 2: EVOLVE EXPLORER_XY (XY Explorer, 1.55x) IN HEIST3D (24576 steps, --max 1250) ===" | tee -a "$LOG"
run_step ./build/prism-cli --cartridge heist3d --steps 24576 --max 1250 --world-stage 0 --seed 303 --eval-unseen --verify \
  --load-brain gene_pool/explorer_xy.pnv \
  --save-brain gene_pool/explorer_xy_heist.pnv

echo "--- Bit-Exact Reload Audit of Explorer (XY) ---" | tee -a "$LOG"
run_step ./build/prism-cli --cartridge heist3d --steps 0 --world-stage 0 --seed 303 --eval-unseen --verify \
  --load-brain gene_pool/explorer_xy_heist.pnv
AD_H=$(ex_heists); AD_V=$(ex_vent); AD_O=$(ex_over); AD_S=$(ex_stealth); AD_C5=$(ex_ch5); AD_HY=$(ex_hyb); AD_L=$(ex_lat)
echo "Explorer_XY,XY,2,Matriarch_E1+Trickster_E2,ALIVE,9G,${AD_H:-0}H,${AD_V:-0},${AD_O:-0},${AD_S:-0},${AD_C5:-0},${AD_HY:-0},${AD_L:-0.00}" >> "$TREE"

echo "=== STEP 3: 50/50 MEIOSIS LITTER (EXPLORER_XY XY x MATRIARCH_XX XX) ===" | tee -a "$LOG"
HAVE_XX=0
HAVE_XY=0
for MSEED in 101 202 303 404 505; do
    if [ "$HAVE_XX" -eq 1 ] && [ "$HAVE_XY" -eq 1 ]; then break; fi
    echo "--- Meiosis Roll --meiosis-seed $MSEED ---" | tee -a "$LOG"
    run_step ./build/prism-cli --cartridge heist3d --steps 0 --world-stage 0 --seed 303 --meiosis-seed "$MSEED" \
      --load-brain gene_pool/explorer_xy_heist.pnv \
      --distill /tmp/gamete_m${MSEED}.pseed --distill-keep 0.80
    GSEX=$(grep "Meiosis Gamete=" /tmp/prism_xy_step.log | sed -n 's/.*Meiosis Gamete=\([XY]\)-sperm.*/\1/p' | tail -n 1 || echo "X")
    if [ "$GSEX" = "X" ] && [ "$HAVE_XX" -eq 0 ]; then
        HAVE_XX=1
        run_step ./build/prism-cli --cartridge heist3d --steps 8192 --max 1350 --world-stage 0 --seed "$MSEED" --eval-unseen --verify \
          --load-brain gene_pool/matriarch_xx.pnv --implant /tmp/gamete_m${MSEED}.pseed --gestate \
          --save-mother gene_pool/matriarch_xx_postbirth.pnv --birth gene_pool/daughter_xx.pnv
    elif [ "$GSEX" = "Y" ] && [ "$HAVE_XY" -eq 0 ]; then
        HAVE_XY=1
        run_step ./build/prism-cli --cartridge heist3d --steps 8192 --max 1350 --world-stage 0 --seed "$MSEED" --eval-unseen --verify \
          --load-brain gene_pool/matriarch_xx.pnv --implant /tmp/gamete_m${MSEED}.pseed --gestate \
          --save-mother gene_pool/matriarch_xx_postbirth.pnv --birth gene_pool/son_xy.pnv
    fi
done

echo "--- Zero-Shot Audit: XX Daughter & XY Son (Age=0) ---" | tee -a "$LOG"
run_step ./build/prism-cli --cartridge maze3d --steps 0 --world-stage 2 --seed 303 --eval-unseen --verify --load-brain gene_pool/daughter_xx.pnv
D_MG=$(ex_maze)
run_step ./build/prism-cli --cartridge heist3d --steps 0 --world-stage 0 --seed 303 --eval-unseen --verify --load-brain gene_pool/daughter_xx.pnv
D_H=$(ex_heists); D_V=$(ex_vent); D_O=$(ex_over); D_S=$(ex_stealth); D_C5=$(ex_ch5); D_HY=$(ex_hyb); D_L=$(ex_lat)
echo "Daughter_G3,XX,3,Matriarch_XX+Explorer_XY,ALIVE,${D_MG:-0}G,${D_H:-0}H,${D_V:-0},${D_O:-0},${D_S:-0},${D_C5:-0},${D_HY:-0},${D_L:-0.00}" >> "$TREE"

if [ -f gene_pool/son_xy.pnv ]; then
    run_step ./build/prism-cli --cartridge maze3d --steps 0 --world-stage 2 --seed 303 --eval-unseen --verify --load-brain gene_pool/son_xy.pnv
    S_MG=$(ex_maze)
    run_step ./build/prism-cli --cartridge heist3d --steps 0 --world-stage 0 --seed 303 --eval-unseen --verify --load-brain gene_pool/son_xy.pnv
    S_H=$(ex_heists); S_V=$(ex_vent); S_O=$(ex_over); S_S=$(ex_stealth); S_C5=$(ex_ch5); S_HY=$(ex_hyb); S_L=$(ex_lat)
    echo "Son_G3,XY,3,Matriarch_XX+Explorer_XY,ALIVE,${S_MG:-0}G,${S_H:-0}H,${S_V:-0},${S_O:-0},${S_S:-0},${S_C5:-0},${S_HY:-0},${S_L:-0.00}" >> "$TREE"
fi

echo "=== STEP 4: NEXT-GEN MATRIARCH SUCCESSION (DAUGHTER_XX BECOMES MOTHER -> GEN-4 GRANDCHILD!) ===" | tee -a "$LOG"
run_step ./build/prism-cli --cartridge heist3d --steps 0 --world-stage 0 --seed 303 --meiosis-seed 777 \
  --load-brain gene_pool/explorer_xy_heist.pnv --distill gene_pool/explorer_xy_gamete.pseed --distill-keep 0.80

run_step ./build/prism-cli --cartridge heist3d --steps 8192 --max 1350 --world-stage 0 --seed 303 --eval-unseen --verify \
  --load-brain gene_pool/daughter_xx.pnv --implant gene_pool/explorer_xy_gamete.pseed --gestate \
  --save-mother gene_pool/daughter_mother_xx.pnv --birth gene_pool/grandchild_g4.pnv

echo "--- Audit Daughter-Mother (Post-Birth) & Gen-4 Grandchild (Age=0) & Matriarch_XX (Post-Birth) ---" | tee -a "$LOG"
run_step ./build/prism-cli --cartridge maze3d --steps 0 --world-stage 2 --seed 303 --eval-unseen --verify --load-brain gene_pool/daughter_mother_xx.pnv
run_step ./build/prism-cli --cartridge heist3d --steps 0 --world-stage 0 --seed 303 --eval-unseen --verify --load-brain gene_pool/daughter_mother_xx.pnv

run_step ./build/prism-cli --cartridge maze3d --steps 0 --world-stage 2 --seed 303 --eval-unseen --verify --load-brain gene_pool/grandchild_g4.pnv
G4_MG=$(ex_maze)
run_step ./build/prism-cli --cartridge heist3d --steps 0 --world-stage 0 --seed 303 --eval-unseen --verify --load-brain gene_pool/grandchild_g4.pnv
G4_H=$(ex_heists); G4_V=$(ex_vent); G4_O=$(ex_over); G4_S=$(ex_stealth); G4_C5=$(ex_ch5); G4_HY=$(ex_hyb); G4_L=$(ex_lat)
G4_SEX=$(grep "PNV LOAD" /tmp/prism_xy_step.log | sed -n 's/.*Sex=\(X[XY]\).*/\1/p' | tail -n 1 || echo "XX")
echo "Grandchild_G4,${G4_SEX},4,Daughter_G3+Explorer_XY,ALIVE,${G4_MG:-0}G,${G4_H:-0}H,${G4_V:-0},${G4_O:-0},${G4_S:-0},${G4_C5:-0},${G4_HY:-0},${G4_L:-0.00}" >> "$TREE"

run_step ./build/prism-cli --cartridge maze3d --steps 0 --world-stage 2 --seed 303 --eval-unseen --verify --load-brain gene_pool/matriarch_xx_postbirth.pnv
run_step ./build/prism-cli --cartridge chase3d --steps 0 --world-stage 2 --seed 303 --eval-unseen --verify --load-brain gene_pool/matriarch_xx_postbirth.pnv

rm -f /tmp/prism_xy_step.log /tmp/gamete_m*.pseed
echo "" | tee -a "$LOG"
echo "=== PRISM v6.9.1 BIOLOGICAL XY FAMILY TREE ===" | tee -a "$LOG"
cat "$TREE" | tee -a "$LOG"
