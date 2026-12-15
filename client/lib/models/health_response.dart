class HealthResponse {
  const HealthResponse({
    required this.status,
    required this.service,
    required this.version,
    required this.pkiInitialized,
    required this.rootCaThumbprint,
    required this.issuingCaThumbprint,
    required this.serverCertificateThumbprint,
  });

  final String status;
  final String service;
  final String? version;
  final bool pkiInitialized;
  final String? rootCaThumbprint;
  final String? issuingCaThumbprint;
  final String? serverCertificateThumbprint;

  bool get isHealthy => status.toLowerCase() == 'ok' && pkiInitialized;

  factory HealthResponse.fromJson(Map<String, dynamic> json) {
    final pki = json['pki'];
    if (pki is! Map<String, dynamic>) {
      throw const FormatException(
        'Health response does not contain a valid pki object.',
      );
    }

    return HealthResponse(
      status: _requiredString(json, 'status'),
      service: _requiredString(json, 'service'),
      version: json['version'] as String?,
      pkiInitialized: pki['initialized'] == true,
      rootCaThumbprint: pki['rootCaThumbprint'] as String?,
      issuingCaThumbprint: pki['issuingCaThumbprint'] as String?,
      serverCertificateThumbprint:
          pki['serverCertificateThumbprint'] as String?,
    );
  }

  static String _requiredString(Map<String, dynamic> json, String key) {
    final value = json[key];
    if (value is! String || value.isEmpty) {
      throw FormatException(
        'Health response field "$key" is missing or invalid.',
      );
    }
    return value;
  }
}
