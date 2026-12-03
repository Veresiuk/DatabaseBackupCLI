param(
    [Parameter(Mandatory = $true)]
    [string]$BackupRoot,

    [Parameter(Mandatory = $true)]
    [string]$Bucket,

    [string]$Prefix = "databasebackupcli",

    [Parameter(Mandatory = $true)]
    [string]$LogPath
)

$ErrorActionPreference = "Stop"

function Write-CloudLog {
    param([string]$Message)

    $timestamp = Get-Date -Format "yyyy-MM-dd HH:mm:ss"
    Add-Content -Path $LogPath -Value "[$timestamp] $Message"
}

if ([string]::IsNullOrWhiteSpace($Bucket) -or $Bucket.Contains("/")) {
    throw "BACKUP_S3_BUCKET must contain an S3 bucket name without a path."
}

if (-not (Test-Path -LiteralPath $BackupRoot -PathType Container)) {
    throw "Backup directory not found: $BackupRoot"
}

$aws = Get-Command "aws.exe" -ErrorAction SilentlyContinue

if ($null -eq $aws) {
    throw "AWS CLI was not found. Install AWS CLI and make sure aws.exe is in PATH."
}

$Prefix = $Prefix.Trim("/")
if ($Prefix -match '(^|/)\.\.?(/|$)') {
    throw "BACKUP_S3_PREFIX must not contain '.' or '..' path segments."
}

$directories = @(
    "postgres",
    "mysql",
    "mongodb",
    "postgres-cluster"
)

foreach ($directory in $directories) {
    $source = Join-Path $BackupRoot $directory

    if (-not (Test-Path -LiteralPath $source -PathType Container)) {
        Write-CloudLog "S3 upload skipped for missing directory: $source"
        continue
    }

    if ([string]::IsNullOrWhiteSpace($Prefix)) {
        $destination = "s3://$Bucket/$directory"
    }
    else {
        $destination = "s3://$Bucket/$Prefix/$directory"
    }

    Write-CloudLog "S3 upload started: $directory"

    $output = & $aws.Source s3 sync `
        $source `
        $destination `
        --only-show-errors 2>&1

    $awsExitCode = $LASTEXITCODE

    foreach ($line in $output) {
        Write-CloudLog ([string]$line)
    }

    if ($awsExitCode -ne 0) {
        Write-CloudLog "S3 upload failed for $directory with exit code $awsExitCode"
        throw "S3 upload failed for $directory with exit code $awsExitCode"
    }

    Write-CloudLog "S3 upload completed: $destination"
}

Write-CloudLog "S3 uploads completed successfully"