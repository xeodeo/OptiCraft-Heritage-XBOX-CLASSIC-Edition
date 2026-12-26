#pragma once

class CommandHandler;

// Registers the Java 1.7.10 additions (/setblock, /summon, /testforblock, /tellraw,
// /achievement, /setworldspawn). Commands1710.cpp.
void registerCommands1710(CommandHandler &handler);
