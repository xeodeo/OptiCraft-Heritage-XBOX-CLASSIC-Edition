"""The official files the recipes read, and where this PC already has them (nothing here is Mojang content)."""
PISTON = "https://piston-data.mojang.com/v1/objects/%s/client.jar"
JARS = {  # key: (sha1, url, path under mcp-diff)
    "1.2.5": ("4a2fac7504182a97dcbcd7560c6392d7c8139928", PISTON, "v125/jars/minecraft.jar"),
    "1.5.2": ("465378c9dc2f779ae1d6e8046ebc46fb53a57968", PISTON, "v152/jars/minecraft.jar"),
    "1.6.4": ("1703704407101cf72bd88e68579e3696ce733ecd", PISTON, "v164/jars/minecraft.jar"),
    "1.7.10": ("e80d9b3bf5085002218d4be59e668bac718abbc6", PISTON, "v1710/jars/minecraft.jar"),
    "1.16.5": ("37fd3c903861eeff3bc24b71eed48f828b5269c8", PISTON, "v1165/client.jar"),
    "26.3": ("e877b6a07acd633fb3bb475002175cec036e7b87", PISTON, "v263/client.jar"),
    # ChocoCraft 4.1.5 from its own page (Modrinth), as its author publishes it.
    "choco": ("ef65122bb79e368a315b44aa32c5e880a1c8dc45",
              "https://cdn.modrinth.com/data/bPTEaC7v/versions/1AmSO7cb/ChocoCraft-4.1.5.jar",
              "chococraft-1710/ChocoCraft-4.1.5.jar"),
}
# Asset indexes (sounds, music, languages). 1.9 is only for the witch and thorns sounds: 1.7.10 has none.
INDEXES = {
    "pre-1.6": "3d8e55480977e32acd9844e545177e69a52f594b",
    "legacy": "770572e819335b6c0a053f8378ad88eda189fc14",
    "1.7.10": "1863782e33ce7b584fc45b037325a1964e095d3e",
    "1.9": "d7aae43ea69d80cc3441bee4179abd791f6534cd",
    "1.16": "f3c4aa96e12951cd2781b3e1c0e8ab82bf719cf2",
}
INDEX_URL = "https://piston-meta.mojang.com/v1/packages/%s/%s.json"


def jar_url(key):
    digest, url, _ = JARS[key]
    return url % digest if "%s" in url else url
