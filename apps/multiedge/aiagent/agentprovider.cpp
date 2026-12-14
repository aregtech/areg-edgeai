/************************************************************************
 * This file is part of the Areg Edge AI project powered by AREG SDK.
 * The project contains multiple examples of using Edge AI based on Areg communication framework.
 *
 *  Areg Edge AI is available as free and open-source software under the MIT License.
 *
 *  For detailed licensing terms, please refer to the LICENSE file included
 *  with this distribution or contact us at info[at]areg.tech.
 *
 *  \copyright   © 2025 Aregtech UG. All rights reserved.
 *  \file        multiedge/aiagent/agentprovider.cpp
 *  \ingroup     Areg Edge AI, AI Multi Edge Device Agent
 *  \author      Artak Avetyan
 *  \brief       Edge AI Agent service provider.
 *
 ************************************************************************/

/************************************************************************
 * Includes
 ************************************************************************/
#include "multiedge/aiagent/agentprovider.hpp"
#include "multiedge/resources/NEMultiEdgeSettings.hpp"
#include "multiedge/aiagent/aiagent.hpp"
#include "areg/base/DateTime.hpp"
#include "areg/component/ComponentThread.hpp"
#include "areg/logging/areg_log.h"

#include <QFileInfo>

DEF_LOG_SCOPE(multiedge_aiagent_AgentProvider, startup_service_interface);
DEF_LOG_SCOPE(multiedge_aiagent_AgentProvider, shutdown_service_interface);
DEF_LOG_SCOPE(multiedge_aiagent_AgentProvider, request_ProcessText);
DEF_LOG_SCOPE(multiedge_aiagent_AgentProvider, request_ProcessVideo);
DEF_LOG_SCOPE(multiedge_aiagent_AgentProvider, process_event);

AgentProvider* AgentProvider::getService(void)
{
    return static_cast<AgentProvider*>(areg::Component::find_by_name(NEMultiEdgeSettings::SERVICE_PROVIDER));
}

void AgentProvider::activateModel(const QString & modelPath)
{
    AgentProvider* service = getService();
    if ((service != nullptr) && (modelPath.isEmpty() == false))
    {
        service->_activateModel(modelPath);
    }
}

void AgentProvider::setTemperature(float newTemp, float newMinP)
{
    AgentProvider* service = getService();
    if ((service != nullptr) && (service->mWorkerThread != nullptr))
    {
        AgentProcessorEvent::send_event( AgentProcessorEventData(AgentProcessorEventData::eAction::ActionTemperature, newTemp, newMinP)
                                      , *(service->mWorkerThread)
                                      , areg::EventPriority::HighPrio);
    }
}

AgentProvider::AgentProvider(const areg::ComponentEntry& entry, areg::ComponentThread& owner)
    : QObject       (nullptr)
    , areg::Component(entry, owner)
    , MultiEdgeProviderBase(static_cast<areg::Component&>(self()))
    , AgentProcessorEventConsumer()
    , mAIAgent      (std::any_cast<AIAgent*>(entry.data()))
    , mAgentState   (eAgentState::StateReady)
    , mListSessions ()
    , mWorkerThread (nullptr)
    , mAgentProcessor()
{
    ASSERT(mAIAgent != nullptr);
}

void AgentProvider::startup_service_interface(areg::Component& holder)
{
    LOG_SCOPE(multiedge_aiagent_AgentProvider, startup_service_interface);
    LOG_DBG("Starting Edge AI agent service, adding AgentProcessorEvent event listener");

    MultiEdgeProviderBase::startup_service_interface(holder);
    AgentProcessorEvent::add_listener(static_cast<AgentProcessorEventConsumer&>(self()), holder.master_thread());
    set_edge_agent(MultiEdge::eEdgeAgent::AgentLLM);
    set_queue_size(0);
    
    connect(this, &AgentProvider::signalServiceStarted    , mAIAgent, &AIAgent::slotServiceStarted    , Qt::ConnectionType::QueuedConnection);
    connect(this, &AgentProvider::signalActiveModelChanged, mAIAgent, &AIAgent::slotActiveModelChanged, Qt::ConnectionType::QueuedConnection);
    connect(this, &AgentProvider::signalQueueSize         , mAIAgent, &AIAgent::slotAgentQueueSize    , Qt::ConnectionType::QueuedConnection);
    connect(this, &AgentProvider::signalEdgeAgent         , mAIAgent, &AIAgent::slotAgentType         , Qt::ConnectionType::QueuedConnection);
    connect(this, &AgentProvider::signalTextRequested     , mAIAgent, &AIAgent::slotTextRequested     , Qt::ConnectionType::QueuedConnection);
    connect(this, &AgentProvider::signalTextProcessed     , mAIAgent, &AIAgent::slotTextProcessed     , Qt::ConnectionType::QueuedConnection);
    
    emit signalServiceStarted(true);
    emit signalEdgeAgent(MultiEdge::eEdgeAgent::AgentLLM);
    emit signalQueueSize(0);
    
    ASSERT(mWorkerThread != nullptr);
    _activateModel(mAIAgent->getActiveModelPath());
}

void AgentProvider::shutdown_service_interface(areg::Component& holder) noexcept
{
    LOG_SCOPE(multiedge_aiagent_AgentProvider, shutdown_service_interface);

    invalidate_edge_agent();
    invalidate_queue_size();
    invalidate_active_model();

    emit signalEdgeAgent(MultiEdge::eEdgeAgent::AgentUnknown);
    emit signalQueueSize(0);
    emit signalActiveModelChanged(QString("N/A"));

    mWorkerThread = nullptr;
    emit signalServiceStarted(false);
    
    disconnect(this, &AgentProvider::signalServiceStarted    , mAIAgent, &AIAgent::slotServiceStarted);
    disconnect(this, &AgentProvider::signalActiveModelChanged, mAIAgent, &AIAgent::slotActiveModelChanged);
    disconnect(this, &AgentProvider::signalQueueSize         , mAIAgent, &AIAgent::slotAgentQueueSize);
    disconnect(this, &AgentProvider::signalEdgeAgent         , mAIAgent, &AIAgent::slotAgentType     );
    disconnect(this, &AgentProvider::signalTextRequested     , mAIAgent, &AIAgent::slotTextRequested );
    disconnect(this, &AgentProvider::signalTextProcessed     , mAIAgent, &AIAgent::slotTextProcessed );

    AgentProcessorEvent::remove_listener(static_cast<AgentProcessorEventConsumer&>(self()), holder.master_thread());
    MultiEdgeProviderBase::shutdown_service_interface(holder);
}

void AgentProvider::request_ProcessText(uint32_t sessionId, uint32_t agentId, const areg::String& textProcess)
{
    LOG_SCOPE(multiedge_aiagent_AgentProvider, request_ProcessText);
    areg::SessionID unblock = unblock_current_request();
    mListSessions.push_back({ unblock, sessionId, agentId, textProcess });
    set_queue_size(static_cast<uint32_t>(mListSessions.size()));

    LOG_DBG("Requested to process text. Agent ID [ %u ], session ID [ %u ], agent state [ %s ]", agentId, sessionId, mAgentState == eAgentState::StateReady ? "Ready" : "Busy");

    emit signalQueueSize(static_cast<uint32_t>(mListSessions.size()));
    emit signalTextRequested(unblock, sessionId, agentId, QString::fromStdString(textProcess.as_string()), areg::DateTime::timestamp());
    if (mAgentState == eAgentState::StateReady)
    {
        mAgentState = eAgentState::StateBusy;
        ASSERT(mWorkerThread != nullptr);
        AgentProcessorEvent::send_event(AgentProcessorEventData(AgentProcessorEventData::eAction::ActionProcessText, unblock, textProcess), *mWorkerThread);
    }
}

void AgentProvider::request_ProcessVideo(uint32_t sessionId, bool agentId, const areg::String& cmdText, const areg::SharedBuffer& dataVideo)
{
    LOG_SCOPE(multiedge_aiagent_AgentProvider, request_ProcessVideo);
}

areg::WorkerThreadConsumer* AgentProvider::worker_thread_consumer(const areg::String& /*consumerName*/, const areg::String& /*workerThreadName*/)
{
    return &mAgentProcessor;
}

void AgentProvider::notify_thread_started(areg::WorkerThreadConsumer& /*consumer*/, areg::WorkerThread& workerThread)
{
    ASSERT(workerThread.is_valid());
    ASSERT(workerThread.is_running());
    mWorkerThread = &workerThread;
}

void AgentProvider::process_event(const AgentProcessorEventData& data)
{
    LOG_SCOPE(multiedge_aiagent_AgentProvider, process_event);
    switch (data.getAction())
    {
    case AgentProcessorEventData::eAction::ActionReplyText:
    {
        LOG_DBG("Processed text....");
        const areg::SharedBuffer& evData = data.getData();
        areg::String reply;
        uint32_t sessionId{0xFFFFFFFFu};
        evData >> sessionId;
        evData >> reply;

        if (!mListSessions.empty())
        {
            const sTextPrompt& prompt = mListSessions.front();
            ASSERT(sessionId == prompt.sessionId);

            emit signalTextProcessed(sessionId, prompt.agentSession, prompt.agentId, QString::fromStdString(reply.as_string()), areg::DateTime::timestamp());
            if (prepare_response(sessionId))
            {
                LOG_DBG("Prepared response, sending response to the Agent [ %u ], session [ %u ], response text length [ %u ]"
                    , prompt.agentId
                    , prompt.agentSession
                    , reply.length());

                response_ProcessText(prompt.agentSession, prompt.agentId, reply);
            }
            else
            {
                LOG_WARN("No response for Agent [ %u ], session [ %u ]", prompt.agentId, prompt.agentSession);
            }

            mListSessions.erase(mListSessions.begin());
            set_queue_size(static_cast<uint32_t>(mListSessions.size()));
            emit signalQueueSize(static_cast<uint32_t>(mListSessions.size()));
            if (!mListSessions.empty())
            {
                const sTextPrompt& nextPrompt = mListSessions.front();
                LOG_DBG("Processing next text prompt in the queue, Agent [ %u ], session [ %u ], current queue size [ %u ]"
                    , nextPrompt.agentId
                    , nextPrompt.agentSession
                    , static_cast<uint32_t>(mListSessions.size()));

                ASSERT(mWorkerThread != nullptr);
                ASSERT(mWorkerThread->is_running());
                AgentProcessorEvent::send_event(AgentProcessorEventData(AgentProcessorEventData::eAction::ActionProcessText, nextPrompt.sessionId, nextPrompt.prompt), *mWorkerThread);
            }
            else
            {
                mAgentState = eAgentState::StateReady;
                LOG_INFO("No more text prompts in the queue, agent state set to Ready");
            }
        }
    }
    break;

    case AgentProcessorEventData::eAction::ActionModelActivated:
    {
        areg::String path;
        data.getData() >> path;
        QString modelPath(QString::fromStdString(path.as_string()));
        if (modelPath.isEmpty() == false)
        {
            QFileInfo fi(modelPath);
            QString fileName(fi.fileName());
            set_active_model(fileName.toStdString());
            emit signalActiveModelChanged(fileName);
        }
    }
    break;

    default:
        break;
    }
}

inline AgentProvider& AgentProvider::self(void)
{
    return *this;
}

inline void AgentProvider::_activateModel(const QString& modelPath)
{
    if (mWorkerThread == nullptr)
        return;
    
    ASSERT(mWorkerThread->is_ready());
    ASSERT(mAIAgent != nullptr);
    areg::String model(modelPath.toStdString());
    float temperature = mAIAgent->getTemperature();
    float probability = mAIAgent->getProbability();
    uint32_t length = mAIAgent->getTextLength();
    uint32_t batch  = mAIAgent->getBatching();
    uint32_t token  = mAIAgent->getTokens();
    uint32_t thread = mAIAgent->getThreads();
    
    AgentProcessorEvent::send_event(AgentProcessorEventData(AgentProcessorEventData::eAction::ActionActivateModel, model)
                                   , *mWorkerThread
                                   , areg::EventPriority::HighPrio);
    
    AgentProcessorEvent::send_event(AgentProcessorEventData(AgentProcessorEventData::eAction::ActionTemperature, temperature, probability)
                                   , *mWorkerThread
                                   , areg::EventPriority::HighPrio);
    
    AgentProcessorEvent::send_event(AgentProcessorEventData(AgentProcessorEventData::eAction::ActionSetLimits, length, token, batch, thread)
                                   , *mWorkerThread
                                   , areg::EventPriority::HighPrio);
}
