#include "aegis/assistant/grounded/sent_request.hpp"

#include <cstddef>
#include <cstdint>
#include <utility>

#include "aegis/assistant/grounded/answer_format.hpp"
#include "aegis/assistant/grounded/context_assembly.hpp"
#include "aegis/assistant/grounded/data_consent.hpp"

namespace aegis::assistant {
namespace {

[[nodiscard]] std::string counted(std::size_t count, const std::string& noun) {
    return std::to_string(count) + ' ' + noun + (count == 1 ? "" : "s");
}

class RequestLister {
public:
    void add(std::string description, std::size_t bytes) {
        total_ += bytes;
        items_.push_back({std::move(description), bytes});
    }

    // One item for each record of a kind, measured as the text it adds to the document.
    template <typename Record, typename Describe>
    void addEach(const std::vector<Record>& records, std::vector<Record> EvidenceSet::* member,
                 Describe describe) {
        for (const Record& record : records) {
            EvidenceSet single;
            (single.*member).push_back(record);
            add(describe(record), renderEvidence(single).size());
        }
    }

    [[nodiscard]] std::vector<DisclosedItem> take(std::size_t documentBytes) {
        if (documentBytes > total_) {
            add("Instructions and findings the Editor added", documentBytes - total_);
        }
        return std::move(items_);
    }

private:
    std::vector<DisclosedItem> items_;
    std::size_t total_ = 0;
};

void addEvidence(RequestLister& list, const EvidenceSet& evidence) {
    list.addEach(evidence.entities, &EvidenceSet::entities, [](const EntityFacts& entity) {
        return "Selection: " + entity.name + " (ID " +
               std::to_string(static_cast<std::uint64_t>(entity.id)) + ")";
    });
    list.addEach(evidence.selectedEvents, &EvidenceSet::selectedEvents,
                 [](const SelectedEventRecord& selected) {
                     return "Selection: event " + selected.event.type + " of run " +
                            std::to_string(selected.runNumber) + ", tick " +
                            std::to_string(selected.event.tick);
                 });
    list.addEach(
        evidence.selectedFindings, &EvidenceSet::selectedFindings,
        [](const BugFindingRecord& finding) { return "Selection: bug finding " + finding.id; });
    if (evidence.run) {
        EvidenceSet single;
        single.run = evidence.run;
        list.add("Last run: " + describeRun(*evidence.run), renderEvidence(single).size());
    }
    list.addEach(evidence.graphs, &EvidenceSet::graphs, [](const GraphSlice& graph) {
        return "Graph: " + counted(graph.nodes.size(), "node") + ", " +
               counted(graph.edges.size(), "relation") +
               (graph.omittedNodes == 0 ? std::string()
                                        : ", " + std::to_string(graph.omittedNodes) + " left out");
    });
    list.addEach(evidence.sources, &EvidenceSet::sources,
                 [](const AttachedSourceFile& file) { return "Source code: " + file.path; });
    list.addEach(evidence.assets, &EvidenceSet::assets,
                 [](const AssetFacts& asset) { return "Asset: " + asset.path; });
    list.addEach(evidence.logEntries, &EvidenceSet::logEntries, [](const LogEntryFacts& entry) {
        return "Log entry: " + entry.level +
               (entry.tick ? " at tick " + std::to_string(*entry.tick) : std::string());
    });
    list.addEach(evidence.componentTypes, &EvidenceSet::componentTypes,
                 [](const ComponentTypeFacts& type) { return "Component type: " + type.name; });
}

} // namespace

SentRequest describeRequest(const AssembledContext& context, std::string document) {
    RequestLister list;
    list.add("Your own text, as you typed it", context.question.size());
    addEvidence(list, context.evidence);

    std::size_t sent = 0;
    std::size_t sentBytes = 0;
    std::size_t leftOut = 0;
    std::size_t leftOutBytes = 0;
    for (const HistoryMessage& message : context.history) {
        ++(message.leftOut ? leftOut : sent);
        (message.leftOut ? leftOutBytes : sentBytes) += message.text.size();
    }
    if (sent > 0) {
        list.add(counted(sent, "earlier message") + " of this chat", sentBytes);
    }
    if (leftOut > 0) {
        list.add("Placeholders for " + counted(leftOut, "earlier message") + " left out",
                 leftOutBytes);
    }
    const std::size_t documentBytes = document.size();
    return {list.take(documentBytes), std::move(document)};
}

} // namespace aegis::assistant
