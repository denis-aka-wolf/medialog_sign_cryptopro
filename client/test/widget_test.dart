import 'package:flutter_test/flutter_test.dart';
import 'package:material_ui/material_ui.dart';
import 'package:medialog_signing_client/main.dart';

void main() {
  testWidgets('API console opens with health request and server address', (tester) async {
    await tester.pumpWidget(const MedialogSigningClientApp());
    expect(find.text('MEDIALOG SIGN  /  API CLIENT'), findsOneWidget);
    expect(find.text('Health'), findsOneWidget);
    expect(find.text('/api/v1/health'), findsOneWidget);
    expect(find.text('SERVER'), findsOneWidget);
    expect(find.byType(FilledButton), findsOneWidget);
  });

  testWidgets('API console exposes separate endpoint tabs', (tester) async {
    await tester.pumpWidget(const MedialogSigningClientApp());
    expect(find.text('Enrollment complete'), findsOneWidget);
    expect(find.text('Create invitation'), findsOneWidget);
    expect(find.text('Sign detached'), findsOneWidget);
    expect(find.text('Verify attached'), findsOneWidget);
  });
}
