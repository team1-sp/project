#include "aegis/assistant/grounded/data_consent.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <numeric>
#include <utility>

#include "aegis/assistant/grounded/answer_format.hpp"

namespace aegis::assistant {
namespace {

constexpr std::size_t maximumExcerptCharacters = 80;
constexpr std::string_view sourceTextPlaceholder = "[left out: contains source-code]";
constexpr std::array<std::string_view, 12> sourceExtensions = {
    ".c", ".cc", ".cpp", ".cxx", ".h", ".hh", ".hpp", ".hxx", ".inl", ".ipp", ".lua", ".py"};

[[nodiscard]] std::string lowerCase(std::string_view text) {
    std::string lower(text);
    std::transform(lower.begin(), lower.end(), lower.begin(), [](unsigned char character) {
        return static_cast<char>(std::tolower(character));
    });
    return lower;
}

[[nodiscard]] bool isWordCharacter(char character) {
    return std::isalnum(static_cast<unsigned char>(character)) != 0 || character == '_';
}

[[nodiscard]] bool contains(const std::vector<std::string>& values, std::string_view value) {
    return std::find(values.begin(), values.end(), value) != values.end();
}

// "name.ext" with `ext` ending the word. `text` is lower case.
[[nodiscard]] bool namesFileWithExtension(std::string_view text, std::string_view extension) {
    for (std::size_t at = text.find(extension); at != std::string_view::npos;
         at = text.find(extension, at + 1)) {
        const std::size_t end = at + extension.size();
        if (at > 0 && isWordCharacter(text[at - 1]) &&
            (end == text.size() || !isWordCharacter(text[end]))) {
            return true;
        }
    }
    return false;
}

// "line 12" as words. `text` is lower case.
[[nodiscard]] bool namesLine(std::string_view text) {
    constexpr std::string_view word = "line ";
    for (std::size_t at = text.find(word); at != std::string_view::npos;
         at = text.find(word, at + 1)) {
        const std::size_t end = at + word.size();
        if ((at == 0 || !isWordCharacter(text[at - 1])) && end < text.size() &&
            std::isdigit(static_cast<unsigned char>(text[end])) != 0) {
            return true;
        }
    }
    return false;
}

// A path in Scripts/ or a source file's name, without the "line N" that ordinary values may hold.
[[nodiscard]] bool namesSourcePath(std::string_view text) {
    const std::string lower = lowerCase(text);
    return lower.find("scripts/") != std::string::npos ||
           std::any_of(sourceExtensions.begin(), sourceExtensions.end(),
                       [&lower](std::string_view extension) {
                           return namesFileWithExtension(lower, extension);
                       });
}

// How a text of the evidence can name source code (srs.fr.33.54).
enum class TextKind {
    // Free text, such as a bug finding's description, where "line 12" names a source line.
    Prose,
    // A value or description, where only a file name or path counts.
    Value,
    // A component's `Type field=value field=value` line.
    ComponentLine,
};

[[nodiscard]] bool isSourceText(std::string_view text, TextKind kind) {
    return kind == TextKind::Prose ? namesSourceFile(text) : namesSourcePath(text);
}

// Calls `visit(label, text, kind)` for every text of `evidence` that the project or a run fills in
// and that may therefore name source code although its record is not source code. The parts that
// are source code as a whole are not visited: attached files, script assets, stack traces and the
// names in graph nodes. Neither are identity facts (names, tags, layers, type and system names)
// and the fields of assets, which count as neither category (srs.fr.33.34, 33.50, 33.52).
template <typename Evidence, typename Visit>
void visitProjectTexts(Evidence& evidence, Visit visit) {
    const auto visitFinding = [&visit](auto& finding) {
        visit("Bug finding description", finding.description, TextKind::Prose);
    };
    const auto visitValues = [&visit](std::string_view label, auto& values) {
        for (auto& [key, value] : values) {
            visit(label, value, TextKind::Value);
        }
    };
    for (auto& entity : evidence.entities) {
        for (auto& component : entity.components) {
            visit("Component values", component.values, TextKind::ComponentLine);
            visit("Component description", component.description, TextKind::Value);
        }
    }
    for (auto& type : evidence.componentTypes) {
        visit("Component description", type.semanticDescription, TextKind::Value);
        for (auto& field : type.fields) {
            visit("Component field", field, TextKind::Value);
        }
    }
    for (auto& selected : evidence.selectedEvents) {
        visitValues("Event data", selected.event.payload);
    }
    for (auto& finding : evidence.selectedFindings) {
        visitFinding(finding);
    }
    if (!evidence.run) {
        return;
    }
    auto& run = *evidence.run;
    visitValues("Test report value", run.reportValues);
    for (auto& line : run.report) {
        visit("Test report reason", line.reason, TextKind::Prose);
    }
    for (auto& finding : run.findings) {
        visitFinding(finding);
    }
    visitValues("Recording header value", run.header);
    for (auto& line : run.schema) {
        visit("Recording schema", line, TextKind::Value);
    }
    for (auto& event : run.events) {
        visitValues("Event data", event.payload);
    }
    for (auto& write : run.writes) {
        visit("Recorded field value", write.value, TextKind::Value);
    }
    for (auto& sample : run.samples) {
        visit("Recorded field value", sample.value, TextKind::Value);
    }
}

// The start of the next ` name=` in a component line at or after `from`, or its end.
[[nodiscard]] std::size_t nextField(std::string_view line, std::size_t from) {
    for (std::size_t at = line.find(' ', from); at != std::string_view::npos;
         at = line.find(' ', at + 1)) {
        std::size_t end = at + 1;
        while (end < line.size() && isWordCharacter(line[end])) {
            ++end;
        }
        if (end > at + 1 && end < line.size() && line[end] == '=') {
            return at;
        }
    }
    return line.size();
}

// A component line with only the values that name source code replaced.
[[nodiscard]] std::string componentLineWithoutSource(std::string_view line) {
    std::size_t at = nextField(line, 0);
    std::string kept(line.substr(0, at));
    while (at < line.size()) {
        const std::size_t value = line.find('=', at) + 1;
        std::size_t end = nextField(line, value);
        // A quoted value ends at a quote, so " name=" inside it does not split it.
        while (value < line.size() && line[value] == '"' && end < line.size() &&
               (end < value + 2 || line[end - 1] != '"')) {
            end = nextField(line, end + 1);
        }
        kept += line.substr(at, value - at);
        const std::string_view text = line.substr(value, end - value);
        kept += namesSourcePath(text) ? sourceTextPlaceholder : text;
        at = end;
    }
    return namesSourcePath(kept) ? std::string(sourceTextPlaceholder) : kept;
}

[[nodiscard]] bool nodeNamesSourceFile(const GraphNode& node) {
    return namesSourceFile(node.id) || namesSourceFile(node.label);
}

[[nodiscard]] bool isEventRelation(const GraphEdge& edge) {
    return edge.relation == "collided with" || edge.relation == "triggered";
}

[[nodiscard]] GraphSlice graphWithout(GraphSlice graph, std::string_view category) {
    const bool telemetry = category == telemetryCategory;
    std::vector<std::string> removed;
    std::erase_if(graph.nodes, [&](const GraphNode& node) {
        const bool remove =
            telemetry ? node.kind == GraphNodeKind::Event : nodeNamesSourceFile(node);
        if (remove) {
            removed.push_back(node.id);
        }
        return remove;
    });
    std::erase_if(graph.edges, [&](const GraphEdge& edge) {
        return (telemetry && isEventRelation(edge)) || contains(removed, edge.from) ||
               contains(removed, edge.to);
    });
    if (!telemetry) {
        for (GraphNode& node : graph.nodes) {
            node.sourceFile.clear();
        }
    }
    return graph;
}

[[nodiscard]] EvidenceSet evidenceWithoutSourceCode(EvidenceSet evidence) {
    evidence.sources.clear();
    std::erase_if(evidence.assets, isScriptAsset);
    for (LogEntryFacts& entry : evidence.logEntries) {
        entry.stackTrace.clear();
        if (namesSourceFile(entry.message)) {
            entry.message = "[message left out: contains source-code]";
        }
    }
    visitProjectTexts(evidence, [](std::string_view, std::string& text, TextKind kind) {
        if (isSourceText(text, kind)) {
            text = kind == TextKind::ComponentLine ? componentLineWithoutSource(text)
                                                   : std::string(sourceTextPlaceholder);
        }
    });
    return evidence;
}

[[nodiscard]] EvidenceSet evidenceWithout(EvidenceSet evidence, std::string_view category) {
    for (GraphSlice& graph : evidence.graphs) {
        graph = graphWithout(std::move(graph), category);
    }
    if (category != telemetryCategory) {
        return evidenceWithoutSourceCode(std::move(evidence));
    }
    evidence.run.reset();
    evidence.selectedEvents.clear();
    evidence.selectedFindings.clear();
    std::erase_if(evidence.logEntries, isRunLogEntry);
    return evidence;
}

// The bytes `evidence` adds to the request document, without the diagnosis derived from it.
[[nodiscard]] std::size_t requestBytes(const EvidenceSet& evidence) {
    return renderEvidence(evidence).size();
}

[[nodiscard]] std::size_t graphBytesOf(const GraphSlice& graph, std::string_view category) {
    EvidenceSet all;
    all.graphs = {graph};
    EvidenceSet rest;
    rest.graphs = {graphWithout(graph, category)};
    const std::size_t allBytes = requestBytes(all);
    const std::size_t restBytes = requestBytes(rest);
    return allBytes > restBytes ? allBytes - restBytes : 0;
}

[[nodiscard]] std::string counted(std::size_t count, std::string_view noun) {
    return std::to_string(count) + ' ' + std::string(noun) + (count == 1 ? "" : "s");
}

[[nodiscard]] std::string excerpt(std::string_view text) {
    const std::string_view line = text.substr(0, text.find('\n'));
    if (line.size() == text.size() && line.size() <= maximumExcerptCharacters) {
        return std::string(line);
    }
    return std::string(line.substr(0, maximumExcerptCharacters)) + "...";
}

} // namespace

std::string describeRun(const RunEvidence& run) {
    std::string text = "Run " + std::to_string(run.runNumber);
    if (run.includedTicks) {
        text += ", Start and ticks " + std::to_string(run.includedTicks->first) + '-' +
                std::to_string(run.includedTicks->last);
    }
    const std::array<std::pair<bool, std::string_view>, 10> kinds = {{
        {!run.report.empty() || !run.reportValues.empty(), "test report"},
        {!run.findings.empty(), "bug findings"},
        {!run.header.empty(), "recording header"},
        {!run.schema.empty(), "recording schema"},
        {!run.injections.empty(), "debug injections"},
        {!run.creations.empty(), "creation records"},
        {!run.events.empty(), "events"},
        {!run.writes.empty(), "field writes"},
        {!run.samples.empty(), "field samples"},
        {!run.positions.empty(), "entity positions"},
    }};
    std::string_view separator = ": ";
    for (const auto& [present, name] : kinds) {
        if (present) {
            text += std::string(separator) + std::string(name);
            separator = ", ";
        }
    }
    return text;
}

namespace {

[[nodiscard]] std::string describeEvent(const SelectedEventRecord& selected) {
    return "Run " + std::to_string(selected.runNumber) + ", tick " +
           std::to_string(selected.event.tick) + ": event " + selected.event.type;
}

// One item per description; the bytes of equal ones add up.
void addOrGrow(std::vector<DisclosedItem>& items, std::string description, std::size_t bytes) {
    const auto known =
        std::find_if(items.begin(), items.end(), [&description](const DisclosedItem& item) {
            return item.description == description;
        });
    if (known == items.end()) {
        items.push_back({std::move(description), bytes});
    } else {
        known->bytes += bytes;
    }
}

// One entry per file name; a name on several nodes adds up.
void addGraphFileNames(std::vector<DisclosedItem>& items, const GraphSlice& graph) {
    std::vector<DisclosedItem> names;
    for (const GraphNode& node : graph.nodes) {
        if (node.sourceFile.empty() && !nodeNamesSourceFile(node)) {
            continue;
        }
        std::string description =
            (node.sourceFile.empty() ? node.label : node.sourceFile) + " (name in the graph)";
        GraphSlice single;
        single.nodes = {node};
        addOrGrow(names, std::move(description), graphBytesOf(single, sourceCodeCategory));
    }
    items.insert(items.end(), names.begin(), names.end());
}

void addSourceCode(std::vector<DisclosedItem>& items, const AssembledContext& context) {
    for (const AttachedSourceFile& file : context.evidence.sources) {
        EvidenceSet single;
        single.sources = {file};
        items.push_back({file.path, requestBytes(single)});
    }
    for (const GraphSlice& graph : context.evidence.graphs) {
        addGraphFileNames(items, graph);
    }
    for (const AssetFacts& asset : context.evidence.assets) {
        if (isScriptAsset(asset)) {
            EvidenceSet single;
            single.assets = {asset};
            items.push_back({asset.path + " (asset details)", requestBytes(single)});
        }
    }
    for (const LogEntryFacts& entry : context.evidence.logEntries) {
        if (namesSourceFile(entry.message)) {
            items.push_back({"Log entry message: " + excerpt(entry.message), entry.message.size()});
        }
        if (!entry.stackTrace.empty()) {
            items.push_back(
                {"Log entry stack trace: " + excerpt(entry.stackTrace), entry.stackTrace.size()});
        }
    }
    std::vector<DisclosedItem> texts;
    visitProjectTexts(
        context.evidence, [&texts](std::string_view label, const std::string& text, TextKind kind) {
            if (isSourceText(text, kind)) {
                addOrGrow(texts, std::string(label) + ": " + excerpt(text), text.size());
            }
        });
    items.insert(items.end(), texts.begin(), texts.end());
    for (const std::string& missing : context.unavailable) {
        if (namesSourceFile(missing)) {
            items.push_back({missing, missing.size()});
        }
    }
}

void addTelemetry(std::vector<DisclosedItem>& items, const AssembledContext& context) {
    for (const SelectedEventRecord& selected : context.evidence.selectedEvents) {
        EvidenceSet single;
        single.selectedEvents = {selected};
        items.push_back({describeEvent(selected), requestBytes(single)});
    }
    for (const BugFindingRecord& finding : context.evidence.selectedFindings) {
        EvidenceSet single;
        single.selectedFindings = {finding};
        items.push_back({"Bug finding " + finding.id, requestBytes(single)});
    }
    if (context.evidence.run) {
        EvidenceSet single;
        single.run = context.evidence.run;
        items.push_back({describeRun(*context.evidence.run), requestBytes(single)});
    }
    for (const GraphSlice& graph : context.evidence.graphs) {
        const GraphSlice rest = graphWithout(graph, telemetryCategory);
        const std::size_t nodes = graph.nodes.size() - rest.nodes.size();
        const std::size_t edges = graph.edges.size() - rest.edges.size();
        if (nodes + edges > 0) {
            items.push_back(
                {"Graph: " + counted(nodes, "event node") + ", " + counted(edges, "event relation"),
                 graphBytesOf(graph, telemetryCategory)});
        }
    }
    for (const LogEntryFacts& entry : context.evidence.logEntries) {
        if (isRunLogEntry(entry)) {
            EvidenceSet single;
            single.logEntries = {entry};
            items.push_back({entry.tick ? "Log entry at tick " + std::to_string(*entry.tick)
                                        : std::string("Log entry of a run"),
                             requestBytes(single)});
        }
    }
}

void addEarlierMessages(std::vector<DisclosedItem>& items, const AssembledContext& context,
                        std::string_view category) {
    std::size_t count = 0;
    std::size_t bytes = 0;
    for (const HistoryMessage& message : context.history) {
        if (contains(message.dataCategories, category)) {
            ++count;
            bytes += message.text.size();
        }
    }
    if (count > 0) {
        items.push_back({counted(count, "earlier message") + " of this chat", bytes});
    }
}

} // namespace

std::size_t CategoryDisclosure::totalBytes() const noexcept {
    return std::accumulate(
        items.begin(), items.end(), std::size_t{0},
        [](std::size_t total, const DisclosedItem& item) { return total + item.bytes; });
}

CategoryDisclosure discloseCategory(const AssembledContext& context, std::string_view category) {
    CategoryDisclosure disclosure{std::string(category), {}};
    if (category == sourceCodeCategory) {
        addSourceCode(disclosure.items, context);
    } else if (category == telemetryCategory) {
        addTelemetry(disclosure.items, context);
    }
    addEarlierMessages(disclosure.items, context, category);
    return disclosure;
}

AssembledContext withoutCategory(AssembledContext context, std::string_view category) {
    context.evidence = evidenceWithout(std::move(context.evidence), category);
    if (category == sourceCodeCategory) {
        std::erase_if(context.unavailable,
                      [](const std::string& missing) { return namesSourceFile(missing); });
    }
    for (HistoryMessage& message : context.history) {
        if (contains(message.dataCategories, category)) {
            message = {message.role, leftOutPlaceholder(category), true, {}};
        }
    }
    // A left-out message may have been the only carrier of the other category too.
    std::erase_if(context.dataCategories, [&](const std::string& carried) {
        const bool classified = carried == sourceCodeCategory || carried == telemetryCategory;
        return carried == category ||
               (classified && discloseCategory(context, carried).items.empty());
    });
    return context;
}

bool isScriptAsset(const AssetFacts& asset) {
    const std::string path = lowerCase(asset.path);
    return asset.isScript || path.starts_with("scripts/") ||
           std::any_of(sourceExtensions.begin(), sourceExtensions.end(),
                       [&path](std::string_view extension) { return path.ends_with(extension); });
}

bool isRunLogEntry(const LogEntryFacts& entry) {
    return entry.loggedDuringRun || entry.tick.has_value();
}

bool namesSourceFile(std::string_view text) {
    return namesSourcePath(text) || namesLine(lowerCase(text));
}

std::string leftOutPlaceholder(std::string_view category) {
    return "[earlier message left out: contains " + std::string(category) + "]";
}

} // namespace aegis::assistant
