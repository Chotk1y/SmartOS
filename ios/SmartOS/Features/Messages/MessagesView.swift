import SwiftUI

struct MessagesView: View {
    @EnvironmentObject private var ble: SmartOSBluetooth
    @State private var draft = ""
    @FocusState private var focused: Bool

    var body: some View {
        NavigationStack {
            VStack(spacing: 0) {
                ScrollViewReader { proxy in
                    ScrollView {
                        LazyVStack(alignment: .leading, spacing: 10) {
                            ForEach(ble.messages) { msg in
                                bubble(msg)
                                    .id(msg.id)
                            }
                        }
                        .padding(16)
                    }
                    .onChange(of: ble.messages.count) { _, _ in
                        if let last = ble.messages.last?.id {
                            withAnimation { proxy.scrollTo(last, anchor: .bottom) }
                        }
                    }
                }

                HStack(spacing: 10) {
                    TextField("Message", text: $draft, axis: .vertical)
                        .textFieldStyle(.plain)
                        .padding(10)
                        .background(Color.primary.opacity(0.06), in: RoundedRectangle(cornerRadius: 12, style: .continuous))
                        .focused($focused)
                        .lineLimit(1...4)

                    Button {
                        ble.sendMessage(draft)
                        draft = ""
                    } label: {
                        Image(systemName: "arrow.up.circle.fill")
                            .font(.title)
                    }
                    .disabled(draft.trimmingCharacters(in: .whitespacesAndNewlines).isEmpty)
                }
                .padding(.horizontal, 16)
                .padding(.vertical, 10)
                .background(.bar)
            }
            .navigationTitle("Messages")
            .background(SOSTheme.grouped)
        }
    }

    private func bubble(_ msg: ChatMessage) -> some View {
        HStack {
            if !msg.fromDevice { Spacer(minLength: 40) }
            VStack(alignment: msg.fromDevice ? .leading : .trailing, spacing: 4) {
                Text(msg.text)
                    .padding(.horizontal, 12)
                    .padding(.vertical, 8)
                    .background(
                        msg.fromDevice ? Color.primary.opacity(0.08) : Color.accentColor,
                        in: RoundedRectangle(cornerRadius: 16, style: .continuous)
                    )
                    .foregroundStyle(msg.fromDevice ? Color.primary : Color.white)
                Text(msg.date, style: .time)
                    .font(.caption2)
                    .foregroundStyle(.tertiary)
            }
            if msg.fromDevice { Spacer(minLength: 40) }
        }
    }
}
