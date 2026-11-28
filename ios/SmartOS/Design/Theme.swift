import SwiftUI

enum SOSTheme {
    static let background = Color(uiColor: .systemBackground)
    static let grouped = Color(uiColor: .systemGroupedBackground)
    static let card = Color(uiColor: .secondarySystemGroupedBackground)
    static let label = Color(uiColor: .label)
    static let secondary = Color(uiColor: .secondaryLabel)
    static let separator = Color(uiColor: .separator)
    static let accent = Color.accentColor

    static let corner: CGFloat = 14
    static let pad: CGFloat = 16
}

struct SOSCard<Content: View>: View {
    @ViewBuilder var content: Content

    var body: some View {
        content
            .padding(SOSTheme.pad)
            .frame(maxWidth: .infinity, alignment: .leading)
            .background(SOSTheme.card, in: RoundedRectangle(cornerRadius: SOSTheme.corner, style: .continuous))
    }
}

struct SOSPrimaryButtonStyle: ButtonStyle {
    func makeBody(configuration: Configuration) -> some View {
        configuration.label
            .font(.headline)
            .foregroundStyle(.white)
            .frame(maxWidth: .infinity)
            .padding(.vertical, 14)
            .background(Color.accentColor.opacity(configuration.isPressed ? 0.75 : 1), in: RoundedRectangle(cornerRadius: 12, style: .continuous))
    }
}

struct SOSSecondaryButtonStyle: ButtonStyle {
    func makeBody(configuration: Configuration) -> some View {
        configuration.label
            .font(.headline)
            .foregroundStyle(Color.accentColor)
            .frame(maxWidth: .infinity)
            .padding(.vertical, 14)
            .background(Color.accentColor.opacity(configuration.isPressed ? 0.18 : 0.12), in: RoundedRectangle(cornerRadius: 12, style: .continuous))
    }
}
