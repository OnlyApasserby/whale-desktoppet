# ===========================================================================
# EX10: migrate assets/lines/*.txt into assets/corpus/*.json (one-shot, rerun safe)
# ---------------------------------------------------------------------------
# Why: built-in corpus and user corpus must share one JSON format and one loader.
#
# Usage (from workspace root):
#   powershell -ExecutionPolicy Bypass -File scripts/convert-lines-to-corpus.ps1
#   powershell -ExecutionPolicy Bypass -File scripts/convert-lines-to-corpus.ps1 -Check
#
# Output:
#   assets/corpus/builtin-lines.json      union of the 9 scene-line files
#   assets/corpus/builtin-dialogue.json   preset Q&A (q| / a|, slot keys preserved)
#
# Rules:
#   * split on the FIRST '|' only (same as core::LineTable / PresetDialogue);
#   * skip empty lines and lines starting with '#';
#   * dialogue answers = object "slot -> array of texts": normal/choice/sensitive
#     use 0/1/2, weather uses weather ids (sunny/rain/...), several texts per slot
#     allowed (same semantics as the original table);
#   * UTF-8 without BOM, 2-space indent, stable property order (diff friendly).
# ---------------------------------------------------------------------------
# NOTE: this file is intentionally ASCII-only. PowerShell 5.1 reads .ps1 as ANSI
# unless the file has a BOM, so non-ASCII literals would be corrupted.

[CmdletBinding()]
param(
    [switch]$Check
)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$linesDir = Join-Path $root 'assets/lines'
$corpusDir = Join-Path $root 'assets/corpus'

$lineFiles = @(
    'lines.txt', 'greet.txt', 'bond.txt', 'meme.txt', 'game.txt',
    'kitten.txt', 'chess.txt', 'tokencatch.txt', 'work.txt'
)

function Read-Lines([string]$path) {
    if (-not (Test-Path $path)) { throw "missing corpus file: $path" }
    $text = [System.IO.File]::ReadAllText($path, [System.Text.Encoding]::UTF8)
    return $text -split "`r?`n"
}

if (-not (Test-Path $corpusDir)) {
    New-Item -ItemType Directory -Path $corpusDir | Out-Null
}

# ---- 1) scene lines -------------------------------------------------------
$entries = New-Object System.Collections.ArrayList
foreach ($name in $lineFiles) {
    $path = Join-Path $linesDir $name
    $count = 0
    foreach ($raw in (Read-Lines $path)) {
        $line = $raw.Trim()
        if ($line.Length -eq 0 -or $line.StartsWith('#')) { continue }
        $idx = $line.IndexOf('|')
        if ($idx -le 0) { continue }
        $key = $line.Substring(0, $idx).Trim()
        $text = $line.Substring($idx + 1).Trim()
        if ($key.Length -eq 0 -or $text.Length -eq 0) { continue }
        [void]$entries.Add([ordered]@{
            type  = 'line'
            scene = $key
            text  = $text
        })
        $count++
    }
    Write-Host ("  {0,-16} {1,5} entries" -f $name, $count)
}

$linesDoc = [ordered]@{
    format  = 'whalepet-corpus'
    version = 1
    name    = 'builtin-lines'
    entries = @($entries)
}

# ---- 2) preset dialogue ---------------------------------------------------
$questions = [ordered]@{}   # id -> ordered question object
$answers = [ordered]@{}     # id -> ordered slot -> list
$order = New-Object System.Collections.ArrayList

foreach ($raw in (Read-Lines (Join-Path $linesDir 'dialogue.txt'))) {
    $line = $raw.Trim()
    if ($line.Length -eq 0 -or $line.StartsWith('#')) { continue }

    if ($line.StartsWith('q|')) {
        $parts = $line.Substring(2).Split('|', 3)
        if ($parts.Length -lt 3) { continue }
        $id = $parts[0].Trim(); $cat = $parts[1].Trim(); $q = $parts[2].Trim()
        if ($id -eq '' -or $q -eq '') { continue }
        if ($questions.Contains($id)) { continue }   # duplicate id: keep first
        $questions[$id] = [ordered]@{ category = $cat; question = $q }
        $answers[$id] = [ordered]@{}
        [void]$order.Add($id)
    }
    elseif ($line.StartsWith('a|')) {
        $parts = $line.Substring(2).Split('|', 3)
        if ($parts.Length -lt 3) { continue }
        $id = $parts[0].Trim(); $slot = $parts[1].Trim(); $a = $parts[2].Trim()
        if ($id -eq '' -or $slot -eq '' -or $a -eq '') { continue }
        if (-not $questions.Contains($id)) { continue }  # orphan answer
        if (-not $answers[$id].Contains($slot)) {
            $answers[$id][$slot] = New-Object System.Collections.ArrayList
        }
        [void]$answers[$id][$slot].Add($a)
    }
}

$dialogEntries = New-Object System.Collections.ArrayList
foreach ($id in $order) {
    $slotObj = [ordered]@{}
    foreach ($slot in $answers[$id].Keys) {
        $slotObj[$slot] = @($answers[$id][$slot])
    }
    [void]$dialogEntries.Add([ordered]@{
        type     = 'dialogue'
        id       = $id
        category = $questions[$id].category
        question = $questions[$id].question
        answers  = $slotObj
    })
}

$dialogueDoc = [ordered]@{
    format  = 'whalepet-corpus'
    version = 1
    name    = 'builtin-dialogue'
    entries = @($dialogEntries)
}

# ---- 3) write -------------------------------------------------------------
function Write-JsonDoc([string]$path, $doc) {
    $json = $doc | ConvertTo-Json -Depth 8
    $utf8 = New-Object System.Text.UTF8Encoding($false)
    [System.IO.File]::WriteAllText($path, $json + "`n", $utf8)
}

$linesPath = Join-Path $corpusDir 'builtin-lines.json'
$dialoguePath = Join-Path $corpusDir 'builtin-dialogue.json'

$qCount = $dialogEntries.Count
$aCount = 0
foreach ($id in $order) {
    foreach ($slot in $answers[$id].Keys) { $aCount += $answers[$id][$slot].Count }
}

Write-Host ("line entries: {0}" -f $linesDoc.entries.Count)
Write-Host ("dialogue entries: {0} questions / {1} answers" -f $qCount, $aCount)

if ($Check) {
    Write-Host 'check mode: no file written'
    exit 0
}

Write-JsonDoc $linesPath $linesDoc
Write-JsonDoc $dialoguePath $dialogueDoc
Write-Host "wrote: $linesPath"
Write-Host "wrote: $dialoguePath"
