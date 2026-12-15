#!/usr/bin/env bash
set -euo pipefail

cd "$(dirname "$0")/.."

EPOCH_SEC="${EPOCH_SEC:-600}" # 10:00 per epoch + instant early-exit on Alive==0!
START_ERA="${START_ERA:-2}"
ERAS="${ERAS:-1}"
CLI="./build/prism-cli"
COLONY="eco_colony"
POOL="gene_pool"
BRAINS="${COLONY}/brains"

mkdir -p "${COLONY}" "${BRAINS}" "${POOL}" "atlas/genetic_map" "atlas/cultural_map" "atlas/fusion_view" "logs"

export RADV_PERFTEST=aco
export DRI_PRIME=1

echo "=== [PRISM v8.5.1 PURE CULTURE] Purity & SG Check ==="
PURITY_HITS=$( (grep -rnEw "goal_|asteroid|maze|drone|glyph|letter|digit|sphere|cube|color|red|green|blue|normal|curv|loophole|switch|phantom|stealth|trap|trickster|heist|key|vault|scanner|laser|alarm|vent|breaker|is_elder|collective" neuro/ include/prism_neuro.h include/prism_subcortex.h include/prism_executive.h || true) | wc -l )
SG_HITS=$( (grep -rnE "Wave64|1u\s*<<\s*lane|gl_SubgroupSize\s*==\s*64" neuro/shaders/thalamus_route.comp neuro/shaders/subcortex_csr.comp neuro/shaders/system2_efe.comp neuro/shaders/neocortex_pack.comp neuro/shaders/neocortex_eyes_dense.comp neuro/shaders/neocortex_step_dense.comp neuro/shaders/neocortex_learn_dense.comp || true) | wc -l )
echo "PURITY_HITS=${PURITY_HITS}"
echo "SG_HITS=${SG_HITS}"
test "${PURITY_HITS}" -eq 0 && test "${SG_HITS}" -eq 0

# 16 unique slots: 8 XX + 8 XY — ALL verified PRS7 SubBlocks=2 (SubNodes=1699)!
FOUNDER_SRCS=(
    "${POOL}/daughter_g1_disc_prs7.pnv"
    "${POOL}/v8_champ_loophole_xy.pnv"
    "${POOL}/v8_champ_disc_xx.pnv"
    "${POOL}/son_g1_loophole_prs7.pnv"
    "${POOL}/v8_champ_g2_xx.pnv"
    "${POOL}/son_g1_prs7.pnv"
    "${POOL}/v805_sovereign_g3.pnv"
    "${POOL}/v8_champ_loophole_xy.pnv"
    "${POOL}/daughter_g1_prs7.pnv"
    "${POOL}/son_g1_loophole_prs7.pnv"
    "${POOL}/grandchild_g2_v804.pnv"
    "${POOL}/son_g1_prs7.pnv"
    "${POOL}/grandchild_g2_v802.pnv"
    "${POOL}/v8_champ_loophole_xy.pnv"
    "${POOL}/v805_mother_g2_exact.pnv"
    "${POOL}/son_g1_loophole_prs7.pnv"
)

ROSTER="${COLONY}/roster.tsv"
: > "${ROSTER}"
rm -f "${BRAINS}"/*.pnv

for i in $(seq 0 15); do
    SEX=$((i % 2))
    SRC="${FOUNDER_SRCS[${i}]}"
    DST="${BRAINS}/agent_$(printf '%02d' ${i}).pnv"
    cp "${SRC}" "${DST}"
    printf "%d\t%d\t0\t%s\n" "${i}" "${SEX}" "${DST}" >> "${ROSTER}"
done

WORLD="${COLONY}/eco_world.bin"
rm -f "${WORLD}"

END_ERA=$((START_ERA + ERAS - 1))
for ERA in $(seq "${START_ERA}" "${END_ERA}"); do
    MATING_OUT="${COLONY}/mating_era${ERA}.tsv"
    SEAT_LIST="${COLONY}/seat_era${ERA}.tsv"
    : > "${MATING_OUT}"
    : > "${SEAT_LIST}"

    EXTRA_SEAT=""
    if [ "${ERA}" -gt 0 ] && [ -f "${COLONY}/seat_era$((ERA-1)).tsv" ] && [ -s "${COLONY}/seat_era$((ERA-1)).tsv" ]; then
        EXTRA_SEAT="--eco-seat-list ${COLONY}/seat_era$((ERA-1)).tsv"
    fi

    echo ""
    echo "================================================================"
    echo "=== [EPOCH ${ERA} | ERA ${ERA} | EPOCH_SEC=${EPOCH_SEC}] ==="
    echo "================================================================"

    "${CLI}" --cartridge eco3d \
        --load-brain "${BRAINS}/agent_00.pnv" \
        --eco-world "${WORLD}" \
        --eco-init-roster "${ROSTER}" \
        --eco-era "${ERA}" \
        --epoch-sec "${EPOCH_SEC}" \
        --steps 2000000 \
        --wish-manifest \
        --eco-mating-out "${MATING_OUT}" \
        ${EXTRA_SEAT} \
        --seed $((820 + ERA * 101))

    if [ -s "${MATING_OUT}" ]; then
        echo "--- [PRS7 REPRODUCTION | Era ${ERA}] ---"
        CHILD_IDX=0
        while IFS=$'\t' read -r MOM DAD MSLOT DSLOT; do
            [ -z "${MOM}" ] && continue
            MSEED=$((9000 + ERA * 100 + CHILD_IDX))
            GAMETE="${COLONY}/gamete_e${ERA}_${CHILD_IDX}.pseed"
            CHILD_PATH="${BRAINS}/child_e${ERA}_s${MSLOT}x${DSLOT}_${CHILD_IDX}.pnv"
            echo "  >>> Pair #${CHILD_IDX}: Mom(Slot ${MSLOT}) x Dad(Slot ${DSLOT})"
            "${CLI}" --cartridge heist3d --steps 0 --world-stage 0 --seed 303 --meiosis-seed "${MSEED}" \
                --load-brain "${DAD}" --distill "${GAMETE}" --distill-keep 0.80 || true
            if [ -s "${GAMETE}" ]; then
                "${CLI}" --cartridge heist3d --steps 2048 --max 720 --world-stage 0 --seed "${MSEED}" --quiet-csv \
                    --load-brain "${MOM}" --implant "${GAMETE}" --gestate \
                    --save-mother "${MOM}" \
                    --birth "${CHILD_PATH}" || true
                if [ -s "${CHILD_PATH}" ]; then
                    printf "%s\t%s\t%s\n" "${CHILD_PATH}" "${MSLOT}" "${DSLOT}" >> "${SEAT_LIST}"
                    CHILD_IDX=$((CHILD_IDX + 1))
                fi
            fi
            if [ "${CHILD_IDX}" -ge 4 ]; then break; fi
        done < "${MATING_OUT}"
    fi
done

echo ""
echo "=== [ATLAS EXPORT CHECK] ==="
ls -lh atlas/genetic_map/pedigree.mmd atlas/cultural_map/culture_network.mmd atlas/fusion_view/gene_x_culture.mmd
