// All indexes the full catalog. Owners includes every animation with any listed action.
// Explicit lists use the animation names from the reanim DSL.
action-group Common {
    types: All;
    actions: [anim_idle];
}

action-group Plant {
    types: Owners;
    actions: [anim_shooting, anim_sleep, anim_explode, anim_head_idle, anim_idle_aquarium, anim_attack];
}

action-group Blink {
    types: Owners;
    actions: [anim_blink, anim_blink2, anim_blink_thrice, anim_blink_twice, anim_blink_twitch];
}

action-group ZombieBody {
    types: Owners;
    actions: [anim_walk, anim_eat, anim_death, anim_swim];
}

action-group BasicZombie {
    types: Owners;
    actions: [anim_idle2, anim_walk2, anim_waterdeath, anim_death2, anim_superlongdeath];
}

action-group Portal {
    types: [Portal_Circle, Portal_Square];
    actions: [anim_appear, anim_dissapear, anim_pulse];
}

action-group Remains {
    types: Owners;
    actions: [anim_crumble];
}
