#!/usr/bin/env bash
set -euo pipefail

mkdir -p gene_pool logs
LOG="logs/run_v690_heist.txt"
REG="gene_pool/registry_e3.csv"
echo "name,role,epoch_born,viability,status,maze3d_goals,heists,cunning,hybrids,mean_latch" > "$REG"
: > "$LOG"

export RADV_PERFTEST=aco
export DRI_PRIME=1

run_step() {
    "$@" 2>&1 | tee /tmp/prism_e3_step.log | tee -a "$LOG"
}

update_registry() {
    local name="$1" role="$2" ep="$3" viab="$4" mg="$5" hg="$6" cun="$7" hyb="$8" lat="$9"
    local status="ALIVE"
    if [ "$viab" -le 0 ]; then
        viab=0
        status="EXTINCT"
    elif [ "$viab" -gt 100 ]; then
        viab=100
    fi
    echo "$name,$role,$ep,$viab,$status,${mg}G,${hg}H,$cun,$hyb,$lat" >> "$REG"
}

extract_cunning() { (grep "HEIST AUDIT" /tmp/prism_e3_step.log || true) | sed -n 's/.*CunningScore=\([-0-9.]*\).*/\1/p' | tail -n 1; }
extract_heists()  { (grep "Heist3D 4-Ep Eval" /tmp/prism_e3_step.log || true) | sed -n 's/.*Heists=\([0-9]*\).*/\1/p' | tail -n 1; }
extract_maze()    { (grep "Frozen 4-Ep 3D Eval" /tmp/prism_e3_step.log || true) | sed -n 's/.*Goals=\([0-9]*\).*/\1/p' | tail -n 1; }
extract_hybrids() { (grep "COGNITIVE DNA" /tmp/prism_e3_step.log || true) | sed -n 's/.*Hybrids=\([0-9]*\).*/\1/p' | tail -n 1; }
extract_latch()   { (grep "COGNITIVE DNA" /tmp/prism_e3_step.log || true) | sed -n 's/.*MeanLatch=\([0-9.]*\).*/\1/p' | tail -n 1; }
extract_viab()    { (grep "Heist3D 4-Ep Eval" /tmp/prism_e3_step.log || true) | sed -n 's/.*Viability=\([0-9]*\)\..*/\1/p' | tail -n 1; }

echo "=== STEP 0: STRICT PURITY CHECK ===" | tee -a "$LOG"
(grep -rnEw "goal_|asteroid|maze|drone|glyph|letter|digit|sphere|cube|color|red|green|blue|normal|curv|loophole|switch|phantom|stealth|trap|trickster|heist|key|vault|scanner|laser|alarm|vent|breaker" neuro/ include/prism_neuro.h || true) | wc -l | tee -a "$LOG"

echo "=== EPOCH 3a: BRAND-NEW WORLD TRIAL (heist3d Zero-Shot) ===" | tee -a "$LOG"
run_step ./build/prism-cli --cartridge heist3d --steps 0 --world-stage 0 --seed 303 --eval-unseen --verify \
  --load-brain gene_pool/mother_e2.pnv
update_registry "Mother_E2" "Matriarch" "0" "70" "9" "$(extract_heists)" "$(extract_cunning)" "0" "0.00"

run_step ./build/prism-cli --cartridge heist3d --steps 0 --world-stage 0 --seed 303 --eval-unseen --verify \
  --load-brain gene_pool/trickster_e2_trained.pnv
T2_H=$(extract_heists); T2_H=${T2_H:-0}; T2_C=$(extract_cunning); T2_C=${T2_C:-0.0}; T2_HY=$(extract_hybrids); T2_HY=${T2_HY:-0}; T2_L=$(extract_latch); T2_L=${T2_L:-0.00}
update_registry "Trickster_E2" "Trickster" "1" "$(( 50 + T2_H * 20 ))" "9" "$T2_H" "$T2_C" "$T2_HY" "$T2_L"

run_step ./build/prism-cli --cartridge heist3d --steps 0 --world-stage 0 --seed 303 --eval-unseen --verify \
  --load-brain gene_pool/child_e2.pnv

run_step ./build/prism-cli --cartridge heist3d --steps 0 --world-stage 0 --seed 707 --eval-unseen --verify
update_registry "Naive_Rookie" "Baseline" "3" "0" "0" "$(extract_heists)" "$(extract_cunning)" "0" "0.00"

echo "=== EPOCH 3b: EVOLVE CHILD_E2 IN HEIST3D (24576 steps, --max 1250) + BIT-EXACT RELOAD ===" | tee -a "$LOG"
run_step ./build/prism-cli --cartridge heist3d --steps 24576 --max 1250 --world-stage 0 --seed 303 --eval-unseen --verify \
  --load-brain gene_pool/child_e2.pnv \
  --save-brain gene_pool/heist_master_e3.pnv
HM_H=$(extract_heists); HM_H=${HM_H:-0}; HM_C=$(extract_cunning); HM_C=${HM_C:-0.0}; HM_HY=$(extract_hybrids); HM_HY=${HM_HY:-0}; HM_L=$(extract_latch); HM_L=${HM_L:-0.00}
update_registry "Heist_Master_E3" "Mastermind" "2" "$(( 70 + HM_H * 15 ))" "9" "$HM_H" "$HM_C" "$HM_HY" "$HM_L"

run_step ./build/prism-cli --cartridge heist3d --steps 0 --world-stage 0 --seed 303 --eval-unseen --verify \
  --load-brain gene_pool/heist_master_e3.pnv \
  --distill gene_pool/heist_e3.pseed --distill-keep 0.80

echo "=== EPOCH 3c: GESTATE MOTHER x HEIST_E3 ON HEIST3D (12288 steps, --max 1350) -> BIRTH GEN-3 ===" | tee -a "$LOG"
run_step ./build/prism-cli --cartridge heist3d --steps 12288 --max 1350 --world-stage 0 --seed 303 --eval-unseen --verify \
  --load-brain gene_pool/mother_e2.pnv \
  --implant gene_pool/heist_e3.pseed --gestate \
  --save-mother gene_pool/mother_e3.pnv \
  --birth gene_pool/child_e3.pnv

echo "=== EPOCH 3d: FINAL ZERO-SHOT GAUNTLET (child_e3 Age=0 + mother_e3 3rd Pregnancy) ===" | tee -a "$LOG"
run_step ./build/prism-cli --cartridge maze3d --steps 0 --world-stage 2 --seed 303 --eval-unseen --verify \
  --load-brain gene_pool/child_e3.pnv
C3_MG=$(extract_maze)
run_step ./build/prism-cli --cartridge heist3d --steps 0 --world-stage 0 --seed 303 --eval-unseen --verify \
  --load-brain gene_pool/child_e3.pnv
C3_H=$(extract_heists); C3_H=${C3_H:-0}; C3_C=$(extract_cunning); C3_C=${C3_C:-0.0}; C3_HY=$(extract_hybrids); C3_HY=${C3_HY:-0}; C3_L=$(extract_latch); C3_L=${C3_L:-0.00}
update_registry "Child_E3" "Gen3_Mastermind" "3" "$(( 75 + C3_H * 15 ))" "${C3_MG:-0}" "$C3_H" "$C3_C" "$C3_HY" "$C3_L"

run_step ./build/prism-cli --cartridge maze3d --steps 0 --world-stage 2 --seed 303 --eval-unseen --verify \
  --load-brain gene_pool/mother_e3.pnv
run_step ./build/prism-cli --cartridge chase3d --steps 0 --world-stage 2 --seed 303 --eval-unseen --verify \
  --load-brain gene_pool/mother_e3.pnv

rm -f /tmp/prism_e3_step.log
echo "" | tee -a "$LOG"
echo "=== PRISM v6.9 EPOCH 3 CHRONICLE ===" | tee -a "$LOG"
cat "$REG" | tee -a "$LOG"
