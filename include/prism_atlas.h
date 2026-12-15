#pragma once
#include "prism_eco.h"
#include "prism_cavern.h"

void prism_atlas_export_epoch(const EcoWorldState *w, const char *atlas_dir);
void prism_atlas_export_cavern(
    const EcoWorldState *w,
    const CavernPool *pool,
    const float agent_pos[16][3],
    const char *atlas_dir);
