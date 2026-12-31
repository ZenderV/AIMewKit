if (advanced) {
    Mask have = a.mark | b.mark;
    double expected = 0, complete = 1, urgentGain = 0;
    for (unsigned k = 0; k < goals.size(); ++k) {
        Mask bit = 1u << k;
        if (!(bit & out.available)) continue;
        if (!(bit & have)) {
            complete = 0;
            continue;
        }
        double q = inheritance(goals[k], *a.genes, *b.genes, f, stim);
        expected += q;
        complete *= q;
        if (supply[k] <= 2) urgentGain += q * (supply[k] == 1 ? 130 : 45);
    }
    double quality = fullChance(*a.cat, *b.cat, stim);
    double freq = std::min(1., rate);
    double speed = .41 + .59 * std::sqrt(freq);
    double strength = 4 * expected * expected + 7 * count(have) + 220 * complete;
    double penalty = f <= .10 ? 1. : std::max(.16, .9 - 1.65 * (f - .10));
    double extra = 0;
    if (!routeBonus.empty()) {
        auto it = routeBonus.find({i, j});
        if (it != routeBonus.end()) extra += it->second;
    }
    if (f <= .10 && complete > 0 && quality > .05) {
        extra += speed * std::sqrt(complete * quality) * (quality >= .9 ? 520 : 220);
    }
    if (production && complete > 0 && quality > 0) {
        double success = quality * complete * std::min(1.7, rate);
        extra += success * (f <= .1 ? 1500. : f <= .18 ? 650. : 170.);
    }
    return extra + speed * strength * penalty * (.55 + .45 * quality) +
           freq * (urgentGain * 1.4 + (f <= .10 ? quality * (85 + 460 * complete) : 0));
}
