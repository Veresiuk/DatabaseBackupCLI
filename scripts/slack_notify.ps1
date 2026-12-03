param(
    [Parameter(Mandatory = $true)]
    [string]$Message,

    [Parameter(Mandatory = $true)]
    [string]$LogPath
)

$webhookUrl = [Environment]::GetEnvironmentVariable(
    "SLACK_WEBHOOK_URL",
    "User"
)

if ([string]::IsNullOrWhiteSpace($webhookUrl)) {
    $timestamp = Get-Date -Format "yyyy-MM-dd HH:mm:ss"
    Add-Content -Path $LogPath `
        -Value "[$timestamp] Slack notification skipped: SLACK_WEBHOOK_URL is not set"
    return
}

$payload = @{ text = $Message } | ConvertTo-Json -Compress

try {
    Invoke-RestMethod `
        -Uri $webhookUrl `
        -Method Post `
        -ContentType "application/json; charset=utf-8" `
        -Body $payload | Out-Null

    $timestamp = Get-Date -Format "yyyy-MM-dd HH:mm:ss"
    Add-Content -Path $LogPath `
        -Value "[$timestamp] Slack notification sent"
}
catch {
    $timestamp = Get-Date -Format "yyyy-MM-dd HH:mm:ss"
    Add-Content -Path $LogPath `
        -Value "[$timestamp] Slack notification failed: $($_.Exception.Message)"
}