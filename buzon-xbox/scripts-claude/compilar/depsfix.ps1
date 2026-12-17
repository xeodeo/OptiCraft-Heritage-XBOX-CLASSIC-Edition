# cl.exe en español escribe "Nota: inclusión del archivo:" con la página de códigos de la
# consola, y ninja solo apunta las dependencias si coincide byte a byte con el prefijo que
# CMake guardó en rules.ninja. Cada árbol lo guardó distinto: wt-xbox-igualada en cp850
# (ó = A2), wt-opti30 en UTF-8 (ó = C3 B3). Si no coinciden, 0 deps por .obj y objetos
# viejos tras cambiar una cabecera (10-12-2026: cámara dentro de la cabeza, crash).
# Uso: Set-DepsCodepage <carpeta build/<preset>>
function Set-DepsCodepage([string]$buildDir) {
  $bytes = [IO.File]::ReadAllBytes((Join-Path $buildDir "CMakeFiles\rules.ninja"))
  $text = [Text.Encoding]::GetEncoding(28591).GetString($bytes)
  $i = $text.IndexOf("msvc_deps_prefix = Nota: inclusi")
  if ($i -lt 0) { return }
  $b = $bytes[$i + "msvc_deps_prefix = Nota: inclusi".Length]
  if ($b -eq 0xA2) { [Console]::OutputEncoding = [Text.Encoding]::GetEncoding(850) }
  else { [Console]::OutputEncoding = [Text.Encoding]::UTF8 }
}
