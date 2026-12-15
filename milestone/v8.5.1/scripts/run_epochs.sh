#!/usr/bin/env bash
set -euo pipefail

mkdir -p gene_pool logs
LOG="logs/run_v681_ecosystem.txt"
REG="gene_pool/registry.csv"
echo "name,role,epoch_born,viability,status,maze3d_goals,loophole_goals,cunning,hybrids" > "$REG"
: > "$LOG"

export RADV_PERFTEST=aco
export DRI_PRIME=1

run_step() {
    "$@" 2>&1 | tee /tmp/prism_step.log | tee -a "$LOG"
}

update_registry() {
    local name="$1" role="$2" ep="$3" viab="$4" mg="$5" lg="$6" cun="$7" hyb="$8"
    local status="ALIVE"
    if [ "$viab" -le 0 ]; then
        viab=0
        status="EXTINCT"
    elif [ "$viab" -gt 100 ]; then
        viab=100
    fi
    echo "$name,$role,$ep,$viab,$status,${mg}G,${lg}G,$cun,$hyb" >> "$REG"
}

extract_cunning() {
    grep "TRICKSTER AUDIT" /tmp/prism_step.log | sed -n 's/.*CunningScore=\([-0-9.]*\).*/\1/p' | tail -n 1 || echo "0.0"
}
extract_loop_goals() {
    grep "Loophole3D 4-Ep Eval" /tmp/prism_step.log | sed -n 's/.*Goals=\([0-9]*\).*/\1/p' | tail -n 1 || echo "0"
}
extract_maze_goals() {
    grep "Frozen 4-Ep 3D Eval" /tmp/prism_step.log | sed -n 's/.*Goals=\([0-9]*\).*/\1/p' | tail -n 1 || echo "0"
}
extract_hybrids() {
    grep "COGNITIVE DNA" /tmp/prism_step.log | sed -n 's/.*Hybrids=\([0-9]*\).*/\1/p' | tail -n 1 || echo "0"
}

echo "=== STEP 0: STRICT PURITY CHECK ===" | tee -a "$LOG"
(grep -rnEw "goal_|asteroid|maze|drone|glyph|letter|digit|sphere|cube|color|red|green|blue|normal|curv|loophole|switch|phantom|stealth|trap|trickster" neuro/ include/prism_neuro.h || true) | wc -l | tee -a "$LOG"

echo "=== EPOCH 1a: EVOLVE CONTINUOUS COGNITIVE DNA ON MALE THINKER (12288 steps) ===" | tee -a "$LOG"
run_step ./build/prism-cli --cartridge discovery3d --steps 12288 --max 1200 --world-stage 2 --seed 303 --eval-unseen --verify \
  --load-brain brains/v651_disc_color.pnv \
  --save-brain gene_pool/male_e1.pnv
MALE_HYB=$(extract_hybrids)

echo "=== EPOCH 1b: BIT-EXACT RELOAD & DISTILL MALE GAMETE ===" | tee -a "$LOG"
run_step ./build/prism-cli --cartridge discovery3d --steps 0 --world-stage 2 --seed 303 --eval-unseen --verify \
  --load-brain gene_pool/male_e1.pnv \
  --distill gene_pool/male_gamete.pseed --distill-keep 0.75

echo "=== EPOCH 1c: EXACT-COORD MATERNAL GESTATION ON DISCOVERY3D (8192 steps) & BIRTH GEN-1 ===" | tee -a "$LOG"
run_step ./build/prism-cli --cartridge discovery3d --steps 8192 --max 1400 --world-stage 2 --seed 303 --eval-unseen --verify \
  --load-brain brains/v632_omni_chase32.pnv \
  --implant gene_pool/male_gamete.pseed --gestate \
  --save-mother gene_pool/mother_e1.pnv \
  --birth gene_pool/child_e1.pnv

echo "=== EPOCH 1d: MOTHER POST-BIRTH BIT-EXACT AUDIT (maze3d + chase3d) ===" | tee -a "$LOG"
run_step ./build/prism-cli --cartridge maze3d --steps 0 --world-stage 2 --seed 303 --eval-unseen --verify \
  --load-brain gene_pool/mother_e1.pnv
M_MG=$(extract_maze_goals)
run_step ./build/prism-cli --cartridge chase3d --steps 0 --world-stage 2 --seed 303 --eval-unseen --verify \
  --load-brain gene_pool/mother_e1.pnv

echo "=== EPOCH 1e: GEN-1 NEWBORN ZERO-SHOT AUDIT (maze3d, Age=0) ===" | tee -a "$LOG"
run_step ./build/prism-cli --cartridge maze3d --steps 0 --world-stage 2 --seed 303 --eval-unseen --verify \
  --load-brain gene_pool/child_e1.pnv
C1_MG=$(extract_maze_goals); C1_HYB=$(extract_hybrids)

echo "=== EPOCH 2a: LOOPHOLE3D TRIAL (Mother, Male, Weak Mutant, Child_E1) ===" | tee -a "$LOG"
run_step ./build/prism-cli --cartridge loophole3d --steps 0 --world-stage 0 --seed 303 --eval-unseen --verify \
  --load-brain gene_pool/mother_e1.pnv
M_CUN=$(extract_cunning); M_LG=$(extract_loop_goals)
update_registry "Mother" "Matriarch" "0" "$(( 70 + M_LG * 10 ))" "$M_MG" "$M_LG" "$M_CUN" "0"

run_step ./build/prism-cli --cartridge loophole3d --steps 0 --world-stage 0 --seed 303 --eval-unseen --verify \
  --load-brain gene_pool/male_e1.pnv
D_CUN=$(extract_cunning); D_LG=$(extract_loop_goals)
update_registry "Male_E1" "Thinker" "1" "$(( 50 + D_LG * 15 - 25 ))" "0" "$D_LG" "$D_CUN" "$MALE_HYB"

run_step ./build/prism-cli --cartridge loophole3d --steps 0 --world-stage 0 --seed 909 --eval-unseen --verify
W_CUN=$(extract_cunning); W_LG=$(extract_loop_goals)
update_registry "Weak_Mutant" "Baseline" "2" "0" "0" "$W_LG" "$W_CUN" "0"

run_step ./build/prism-cli --cartridge loophole3d --steps 0 --world-stage 0 --seed 303 --eval-unseen --verify \
  --load-brain gene_pool/child_e1.pnv
C1_CUN=$(extract_cunning); C1_LG=$(extract_loop_goals)
update_registry "Child_E1" "Gen1_Heir" "1" "$(( 60 + C1_LG * 10 ))" "$C1_MG" "$C1_LG" "$C1_CUN" "$C1_HYB"

echo "=== EPOCH 2b: TRAIN GEN-1 ON LOOPHOLE3D (16384 steps) & VERIFY BIT-EXACT RELOAD ===" | tee -a "$LOG"
run_step ./build/prism-cli --cartridge loophole3d --steps 16384 --max 1200 --world-stage 0 --seed 303 --eval-unseen --verify \
  --load-brain gene_pool/child_e1.pnv \
  --save-brain gene_pool/trickster_e2_trained.pnv
T_CUN=$(extract_cunning); T_LG=$(extract_loop_goals); T_HYB=$(extract_hybrids)
update_registry "Trickster_E2" "Trickster" "1" "$(( 65 + T_LG * 10 ))" "$C1_MG" "$T_LG" "$T_CUN" "$T_HYB"

run_step ./build/prism-cli --cartridge loophole3d --steps 0 --world-stage 0 --seed 303 --eval-unseen --verify \
  --load-brain gene_pool/trickster_e2_trained.pnv \
  --distill gene_pool/trickster_e2.pseed --distill-keep 0.75

echo "=== EPOCH 2c: GESTATE MOTHER x TRICKSTER E2 ON LOOPHOLE3D (8192 steps) -> BIRTH GEN-2 ===" | tee -a "$LOG"
run_step ./build/prism-cli --cartridge loophole3d --steps 8192 --max 1400 --world-stage 0 --seed 303 --eval-unseen --verify \
  --load-brain gene_pool/mother_e1.pnv \
  --implant gene_pool/trickster_e2.pseed --gestate \
  --save-mother gene_pool/mother_e2.pnv \
  --birth gene_pool/child_e2.pnv

echo "=== EPOCH 2d: GEN-2 NEWBORN ZERO-SHOT AUDIT (maze3d + loophole3d) & MOTHER AUDIT ===" | tee -a "$LOG"
run_step ./build/prism-cli --cartridge maze3d --steps 0 --world-stage 2 --seed 303 --eval-unseen --verify \
  --load-brain gene_pool/child_e2.pnv
C2_MG=$(extract_maze_goals)
run_step ./build/prism-cli --cartridge loophole3d --steps 0 --world-stage 0 --seed 303 --eval-unseen --verify \
  --load-brain gene_pool/child_e2.pnv
C2_CUN=$(extract_cunning); C2_LG=$(extract_loop_goals); C2_HYB=$(extract_hybrids)
update_registry "Child_E2" "Gen2_Heir" "2" "$(( 75 + C2_LG * 10 ))" "$C2_MG" "$C2_LG" "$C2_CUN" "$C2_HYB"

run_step ./build/prism-cli --cartridge maze3d --steps 0 --world-stage 2 --seed 303 --eval-unseen --verify \
  --load-brain gene_pool/mother_e2.pnv
run_step ./build/prism-cli --cartridge chase3d --steps 0 --world-stage 2 --seed 303 --eval-unseen --verify \
  --load-brain gene_pool/mother_e2.pnv

rm -f /tmp/prism_step.log
echo "" | tee -a "$LOG"
echo "=== PRISM v6.8.1 ECOSYSTEM CHRONICLE ===" | tee -a "$LOG"
cat "$REG" | tee -a "$LOG"
