// p_logro: un logro con valor 0 que manda el servidor no cuenta como conseguido (Java 1.7.10: writeStat > 0); uno local si.
#include "StatFileWriter.h"
#include "Achievement.h"
#include <cstdio>
int main() {
	Achievement padre(900, "p", 0, 0, (ItemStack *)nullptr, nullptr), hijo(901, "h", 1, 0, (ItemStack *)nullptr, &padre);
	int mal = 0; auto ve = [&](const char *t, bool a, bool b) { printf("%-34s %s\n", t, a == b ? "BIEN" : "MAL"); mal += a != b; };
	StatFileWriter w;
	ve("sin entrada: no", w.hasAchievementUnlocked(&padre), false);
	w.setStat(&padre, 0); ve("servidor manda 0: no", w.hasAchievementUnlocked(&padre), false);
	ve("  y el hijo sigue cerrado", w.canUnlockAchievement(&hijo), false);
	w.setStat(&padre, 1); ve("servidor manda 1: si", w.hasAchievementUnlocked(&padre), true);
	ve("  y el hijo se puede", w.canUnlockAchievement(&hijo), true);
	StatFileWriter l; l.readStat(&padre, 1); ve("local +1: si", l.hasAchievementUnlocked(&padre), true); ve("  valor local 1", l.writeStat(&padre) == 1, true);
	return mal;
}
