param([int]$Port = 18089)

$ErrorActionPreference = 'Stop'
$root = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$tempRoot = Join-Path ([System.IO.Path]::GetTempPath()) ("SmartLibraryApiTest_" + [guid]::NewGuid().ToString('N'))
$testId = 999999990
$server = $null
$created = $false

function Assert-StatusCode([int]$Expected, [scriptblock]$Request) {
    $actual = 200
    try {
        & $Request | Out-Null
    } catch {
        if ($_.Exception.Response) {
            $actual = [int]$_.Exception.Response.StatusCode
        } else {
            throw
        }
    }
    if ($actual -ne $Expected) {
        throw "Expected HTTP $Expected, received $actual."
    }
}

try {
    New-Item -ItemType Directory -Path (Join-Path $tempRoot 'backend') -Force | Out-Null
    Copy-Item -Path (Join-Path $root 'frontend') -Destination $tempRoot -Recurse
    Copy-Item -LiteralPath (Join-Path $root 'backend\books.json') -Destination (Join-Path $tempRoot 'backend\books.json')
    Copy-Item -LiteralPath (Join-Path $root 'smartlibrary.exe') -Destination (Join-Path $tempRoot 'smartlibrary.exe')

    $server = Start-Process -FilePath (Join-Path $tempRoot 'smartlibrary.exe') `
        -ArgumentList $Port -WorkingDirectory $tempRoot -WindowStyle Hidden -PassThru
    $base = "http://127.0.0.1:$Port"
    $ready = $false
    for ($attempt = 0; $attempt -lt 50; $attempt++) {
        if ($server.HasExited) { throw "Server exited with code $($server.ExitCode)." }
        try {
            $initial = Invoke-RestMethod -Uri "$base/api/stats" -TimeoutSec 2
            $ready = $true
            break
        } catch {
            Start-Sleep -Milliseconds 200
        }
    }
    if (-not $ready) { throw 'Server did not become ready.' }
    if (-not $initial.inSync) { throw 'Initial library state is invalid.' }

    $resultsPath = Join-Path $tempRoot 'backend\benchmark_results.json'
    [System.IO.File]::WriteAllText($resultsPath, '{invalid json')
    Assert-StatusCode 500 { Invoke-RestMethod -Uri "$base/api/benchmark/results" }
    [System.IO.File]::WriteAllText($resultsPath, '[]')
    Assert-StatusCode 500 { Invoke-RestMethod -Uri "$base/api/benchmark/results" }
    Remove-Item -LiteralPath $resultsPath
    Assert-StatusCode 404 { Invoke-RestMethod -Uri "$base/api/benchmark/results" }

    Assert-StatusCode 400 {
        Invoke-RestMethod -Uri "$base/api/books" -Method Post -ContentType 'application/json' -Body '{'
    }
    Assert-StatusCode 400 {
        Invoke-RestMethod -Uri "$base/api/books" -Method Post -ContentType 'application/json' `
            -Body '{"id":18446744073709551615,"title":"X","author":"Y","category":"Z"}'
    }
    Assert-StatusCode 415 {
        Invoke-RestMethod -Uri "$base/api/books" -Method Post -ContentType 'text/plain' -Body '{}'
    }
    Assert-StatusCode 400 {
        Invoke-RestMethod -Uri "$base/api/books" -Method Post -ContentType 'application/json' `
            -Body '{"id":1,"title":"","author":"Author","category":"Category"}'
    }

    $newBook = @{ id = $testId; title = 'API test'; author = 'Original author'; category = 'Test' } |
        ConvertTo-Json -Compress
    $createdBook = Invoke-RestMethod -Uri "$base/api/books" -Method Post `
        -ContentType 'APPLICATION/JSON; charset=utf-8' -Body $newBook
    $created = $true
    if ($createdBook.book.id -ne $testId) { throw 'Create response has the wrong book ID.' }
    Assert-StatusCode 409 {
        Invoke-RestMethod -Uri "$base/api/books" -Method Post -ContentType 'application/json' -Body $newBook
    }

    $details = @{ title = 'Updated API test'; author = 'Updated author'; category = 'Updated category' } |
        ConvertTo-Json -Compress
    $updated = Invoke-RestMethod -Uri "$base/api/books/$testId" -Method Put `
        -ContentType 'application/json' -Body $details
    if ($updated.book.title -ne 'Updated API test') { throw 'Metadata update failed.' }
    foreach ($structure in @('array', 'avl', 'hash')) {
        $found = Invoke-RestMethod -Uri "${base}/api/books/${testId}?structure=${structure}"
        if ($found.book.author -ne 'Updated author') { throw "Updated record missing from $structure." }
    }
    Assert-StatusCode 400 {
        Invoke-RestMethod -Uri "$base/api/books/$testId" -Method Put `
            -ContentType 'application/json' -Body '{"title":"Incomplete"}'
    }
    Assert-StatusCode 404 {
        Invoke-RestMethod -Uri "$base/api/books/999999989" -Method Put `
            -ContentType 'application/json' -Body $details
    }

    Assert-StatusCode 400 {
        Invoke-RestMethod -Uri "$base/api/books/$testId/status" -Method Put `
            -ContentType 'application/json' -Body '{"status":"Issued"}'
    }
    $issue = @{ status = 'Issued'; studentName = 'Student One'; studentId = 'S-1001' } |
        ConvertTo-Json -Compress
    Invoke-RestMethod -Uri "$base/api/books/$testId/status" -Method Put `
        -ContentType 'application/json' -Body $issue | Out-Null
    $issuedBook = (Invoke-RestMethod -Uri "$base/api/books/$testId").book
    if ($issuedBook.studentName -ne 'Student One' -or $issuedBook.studentId -ne 'S-1001') {
        throw 'Issue did not save the borrowing student.'
    }
    Assert-StatusCode 409 {
        Invoke-RestMethod -Uri "$base/api/books/$testId/status" -Method Put `
            -ContentType 'application/json' -Body $issue
    }
    Assert-StatusCode 400 {
        Invoke-RestMethod -Uri "$base/api/books/$testId/status" -Method Put `
            -ContentType 'application/json' -Body '{"status":"Lost"}'
    }
    Invoke-RestMethod -Uri "$base/api/books/$testId/status" -Method Put `
        -ContentType 'application/json' -Body '{"status":"Available"}' | Out-Null
    $returnedBook = (Invoke-RestMethod -Uri "$base/api/books/$testId").book
    if ($returnedBook.status -ne 'Available' -or $returnedBook.studentName -or $returnedBook.studentId) {
        throw 'Return did not clear the current borrower.'
    }
    $issue = @{ status = 'Issued'; studentName = 'Student One'; studentId = 'S-1001' } |
        ConvertTo-Json -Compress
    Invoke-RestMethod -Uri "$base/api/books/$testId/status" -Method Put `
        -ContentType 'application/json' -Body $issue | Out-Null
    Assert-StatusCode 400 { Invoke-RestMethod -Uri "$base/api/books?structure=unknown" }
    Assert-StatusCode 404 { Invoke-RestMethod -Uri "$base/api/books/999999989" }

    $afterUpdates = Invoke-RestMethod -Uri "$base/api/stats"
    $expectedTotal = [int]$initial.total + 1
    $expectedIssued = [int]$initial.issued + 1
    if (-not $afterUpdates.inSync -or $afterUpdates.total -ne $expectedTotal -or
        $afterUpdates.issued -ne $expectedIssued) {
        throw 'Data structures or dashboard counts are inconsistent.'
    }
    Invoke-RestMethod -Uri "$base/api/books/$testId" -Method Delete | Out-Null
    $created = $false
    Assert-StatusCode 404 { Invoke-RestMethod -Uri "$base/api/books/$testId" }
    $final = Invoke-RestMethod -Uri "$base/api/stats"
    if ($final.total -ne $initial.total -or -not $final.inSync) { throw 'API test cleanup failed.' }
    Write-Output 'API integration tests passed.'
} finally {
    if ($created -and $server -and -not $server.HasExited) {
        try {
            Invoke-RestMethod -Uri "$base/api/books/$testId" -Method Delete | Out-Null
        } catch {
            Write-Warning "Could not delete the temporary API record: $($_.Exception.Message)"
        }
    }
    if ($server -and -not $server.HasExited) {
        Stop-Process -Id $server.Id
        Wait-Process -Id $server.Id -ErrorAction SilentlyContinue
    }
    if (Test-Path -LiteralPath $tempRoot) {
        Remove-Item -LiteralPath $tempRoot -Recurse -Force
    }
}
