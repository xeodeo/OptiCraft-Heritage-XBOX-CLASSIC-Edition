p="src/pc/minecraft/WorldRendererPcLegacy.cpp"
s=open(p,encoding="utf-8",newline="").read(); crlf="\r\n" in s; s=s.replace("\r\n","\n")
def r(a,b):
    global s
    assert s.count(a)==1,(s.count(a),a[:70]); s=s.replace(a,b)
r("""    const bool centralSectionEmpty = !pcLegacyBuildActive &&
        pcLegacyCentralSectionIsEmpty(worldObj, x0, y0, z0);
""","""    // Also asked while the build is active. An air section starts without its
    // neighbour columns; when that first step used up its time, the next one
    // wanted them after all, and at the edge of the loaded area they never come.
    // Such a build stayed active for good, and as there is one staging buffer it
    // stopped every other section from being built (buzon 263).
    const bool centralSectionEmpty = pcLegacyCentralSectionIsEmpty(worldObj, x0, y0, z0);
""")
r("""    if (requestedDependencies > 0)
        return false;

    if (!pcLegacyBuildActive)
""","""    if (requestedDependencies > 0)
    {
        // A block placed in that air section meanwhile: start over once the
        // neighbours are there instead of holding the staging buffer.
        pcLegacyResetBuildState();
        return false;
    }

    if (!pcLegacyBuildActive)
""")
r("""            if (requestedDependencies >= PC_LEGACY_RENDERER_DEPENDENCY_REQUESTS_PER_STEP)
                return false;
""","""            if (requestedDependencies >= PC_LEGACY_RENDERER_DEPENDENCY_REQUESTS_PER_STEP)
            {
                const bool didWork = pcLegacyStepDidWork;
                pcLegacyResetBuildState();
                pcLegacyStepDidWork = didWork;
                return false;
            }
""")
s=s.replace("""        pcLegacyResetBuildState();
        return false;
    }

    if (!pcLegacyBuildActive)
""","""        const bool didWork = pcLegacyStepDidWork;
        pcLegacyResetBuildState();
        pcLegacyStepDidWork = didWork;
        return false;
    }

    if (!pcLegacyBuildActive)
""")
open(p,"w",encoding="utf-8",newline="").write(s.replace("\n","\r\n") if crlf else s)
