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
 *  \file        multiedge/edgedevice/agentconsumer.cpp
 *  \ingroup     Areg Edge AI, Edge Device
 *  \author      Artak Avetyan
 *  \brief       Edge AI Agent service consumer.
 *
 ************************************************************************/

/************************************************************************
 * Includes
 ************************************************************************/

#include "multiedge/edgedevice/agentconsumer.hpp"
#include "multiedge/resources/NEMultiEdgeSettings.hpp"
#include "areg/base/DateTime.hpp"
#include "areg/base/MathDefs.hpp"
#include "areg/component/ComponentLoader.hpp"
#include "areg/component/ComponentThread.hpp"
#include "areg/base/SharedBuffer.hpp"
#include "areg/component/ServiceDefs.hpp"
#include "areg/logging/areg_log.h"

#include "multiedge/edgedevice/edgedevice.hpp"
#include <QApplication>

DEF_LOG_SCOPE(multiedge_edgedevice_AgentConsumer, processText);
DEF_LOG_SCOPE(multiedge_edgedevice_AgentConsumer, processVideo);
DEF_LOG_SCOPE(multiedge_edgedevice_AgentConsumer, service_connected);
DEF_LOG_SCOPE(multiedge_edgedevice_AgentConsumer, on_active_model_update);
DEF_LOG_SCOPE(multiedge_edgedevice_AgentConsumer, on_queue_size_update);
DEF_LOG_SCOPE(multiedge_edgedevice_AgentConsumer, on_edge_agent_update);
DEF_LOG_SCOPE(multiedge_edgedevice_AgentConsumer, response_ProcessText);
DEF_LOG_SCOPE(multiedge_edgedevice_AgentConsumer, response_ProcessVideo);
DEF_LOG_SCOPE(multiedge_edgedevice_AgentConsumer, request_ProcessText_failed);
DEF_LOG_SCOPE(multiedge_edgedevice_AgentConsumer, request_ProcessVideo_failed);

areg::String AgentConsumer::mConsumerName;

bool AgentConsumer::processText(uint32_t id, const QString& text)
{
    LOG_SCOPE(multiedge_edgedevice_AgentConsumer, processText);
    
    AgentConsumer* comp = AgentConsumer::getService();
    if ((comp != nullptr) && comp->is_connected())
    {
        LOG_DBG("Sending text to agent consumer, id: %u", id);
        comp->request_ProcessText(id, comp->mConsumerId, areg::String(text.toStdString()));
        return true;
    }

    LOG_ERR("Failed to send text to agent consumer, id: %u", id);
    return false;
}

bool AgentConsumer::processVideo(uint32_t id, const QString& cmdText, const areg::SharedBuffer& video)
{
    LOG_SCOPE(multiedge_edgedevice_AgentConsumer, processVideo);
    
    AgentConsumer* comp = AgentConsumer::getService();
    if ((comp != nullptr) && comp->is_connected())
    {
        LOG_DBG("Sending video to agent consumer, id: %u", id);
        comp->request_ProcessVideo(id, comp->mConsumerId, areg::String(cmdText.toStdString()), video);
        return true;
    }

    LOG_ERR("Failed to send video to agent consumer, id: %u", id);
    return false;
}

areg::Model AgentConsumer::createModel(const QString& name, EdgeDevice * context)
{
    areg::Model model(NEMultiEdgeSettings::MODEL_CONSUMER);
    if (name.isEmpty() == false)
    {
        AgentConsumer::mConsumerName = name.toStdString();
        areg::ComponentThreadEntry & listThreads = model.add_thread(NEMultiEdgeSettings::AGENT_THREAD);
        areg::ComponentEntry& component = listThreads.add_component<AgentConsumer>(AgentConsumer::mConsumerName);
        component.add_dependency_service(NEMultiEdgeSettings::SERVICE_PROVIDER);
        component.set_data(std::make_any<EdgeDevice *>(context));
    }

    return model;
}

AgentConsumer* AgentConsumer::getService(void)
{
    return static_cast<AgentConsumer*>(AgentConsumer::mConsumerName.is_empty() ? nullptr : areg::Component::find_by_name(AgentConsumer::mConsumerName));
}

AgentConsumer::AgentConsumer(const areg::ComponentEntry& entry, areg::ComponentThread& owner)
    : areg::Component    (entry, owner)
    , MultiEdgeConsumerBase(entry.mDependencyServices[0].mRoleName, owner)
    , QObject            ( )
    , mConsumerId        (areg::CHECKSUM_IGNORE)
    , mEdgeDevice        (std::any_cast<EdgeDevice *>(entry.data()))
{
    ASSERT(mEdgeDevice != nullptr);
    QObject::connect(this, &AgentConsumer::signalServiceConnected, mEdgeDevice, &EdgeDevice::slotServiceAvailable, Qt::ConnectionType::QueuedConnection);
}

AgentConsumer::~AgentConsumer(void)
{
    ASSERT(mEdgeDevice != nullptr);
    QObject::disconnect(this, &AgentConsumer::signalServiceConnected, mEdgeDevice, &EdgeDevice::slotServiceAvailable);
}

bool AgentConsumer::service_connected(areg::ServiceConnectionState status, areg::ProxyBase& proxy)
{
    LOG_SCOPE(multiedge_edgedevice_AgentConsumer, service_connected);

    bool result = MultiEdgeConsumerBase::service_connected(status, proxy);
    if (result)
    {
        ASSERT(service_proxy() == &proxy);
        bool isConnected(status == areg::ServiceConnectionState::Connected);
        LOG_DBG("AgentConsumer service connection status: %s", areg::as_string(status));
        
        notify_on_active_model_update(isConnected);
        notify_on_queue_size_update(isConnected);
        notify_on_edge_agent_update(isConnected);
        mConsumerId = isConnected ? areg::crc32_calculate(role_name().as_string()) : areg::CHECKSUM_IGNORE;
        
        ASSERT(mEdgeDevice != nullptr);
        if (isConnected)
        {
            connect(this, &AgentConsumer::signalActiveModelChanged   , mEdgeDevice, &EdgeDevice::slotActiveModelChanged    , Qt::ConnectionType::QueuedConnection);
            connect(this, &AgentConsumer::signalAgentQueueSize       , mEdgeDevice, &EdgeDevice::slotAgentQueueSize        , Qt::ConnectionType::QueuedConnection);
            connect(this, &AgentConsumer::signalAgentType            , mEdgeDevice, &EdgeDevice::slotAgentType             , Qt::ConnectionType::QueuedConnection);
            connect(this, &AgentConsumer::signalTextProcessed        , mEdgeDevice, &EdgeDevice::slotTextProcessed         , Qt::ConnectionType::QueuedConnection);
            connect(this, &AgentConsumer::signalVideoProcessed       , mEdgeDevice, &EdgeDevice::slotVideoProcessed        , Qt::ConnectionType::QueuedConnection);
            connect(this, &AgentConsumer::signalAgentProcessingFailed, mEdgeDevice, &EdgeDevice::slotAgentProcessingFailed , Qt::ConnectionType::QueuedConnection);
        }
        else
        {
            disconnect(this, &AgentConsumer::signalActiveModelChanged   , mEdgeDevice, &EdgeDevice::slotActiveModelChanged);
            disconnect(this, &AgentConsumer::signalAgentType            , mEdgeDevice, &EdgeDevice::slotAgentType);
            disconnect(this, &AgentConsumer::signalTextProcessed        , mEdgeDevice, &EdgeDevice::slotTextProcessed);
            disconnect(this, &AgentConsumer::signalVideoProcessed       , mEdgeDevice, &EdgeDevice::slotVideoProcessed);
            disconnect(this, &AgentConsumer::signalAgentProcessingFailed, mEdgeDevice, &EdgeDevice::slotAgentProcessingFailed);
        }
        
        emit signalServiceConnected(isConnected);
    }

    return result;
}

void AgentConsumer::on_active_model_update(const areg::String& ActiveModel, areg::DataState state)
{
    LOG_SCOPE(multiedge_edgedevice_AgentConsumer, on_active_model_update);
    LOG_DBG("Agent's model updated, new model: %s, state: %s", ActiveModel.as_string(), areg::as_string(state));
    
    emit signalActiveModelChanged(state == areg::DataState::DataIsOK ? QString::fromStdString(ActiveModel.as_string()) : QString());
}

void AgentConsumer::on_queue_size_update(uint32_t QueueSize, areg::DataState state)
{
    LOG_SCOPE(multiedge_edgedevice_AgentConsumer, on_queue_size_update);
    LOG_DBG("Agent queue size update, size: %u, state: %s", QueueSize, areg::as_string(state));

    emit signalAgentQueueSize(state == areg::DataState::DataIsOK ? QueueSize : 0u);
}

void AgentConsumer::on_edge_agent_update(MultiEdge::eEdgeAgent EdgeAgent, areg::DataState state)
{
    LOG_SCOPE(multiedge_edgedevice_AgentConsumer, on_edge_agent_update);
    LOG_DBG("Edge agent update, type: %s, state: %s", MultiEdge::as_string(EdgeAgent), areg::as_string(state));

    emit signalAgentType(state == areg::DataState::DataIsOK ? EdgeAgent : MultiEdge::eEdgeAgent::AgentUnknown);
}

void AgentConsumer::response_ProcessText(uint32_t sessionId, uint32_t agentId, const areg::String& textReplied)
{
    LOG_SCOPE(multiedge_edgedevice_AgentConsumer, response_ProcessText);
    ASSERT(agentId == mConsumerId);

    if (agentId == mConsumerId)
    {
        LOG_DBG("Received text reply, sessionId: %u, agentId: %u", sessionId, agentId);
        emit signalTextProcessed(sessionId, QString::fromStdString(textReplied.as_string()), areg::DateTime::timestamp());
    }
    else
    {
        LOG_ERR("Received text reply, but agentId does not match, sessionId: %u, agentId: %u", sessionId, agentId);
        emit signalAgentProcessingFailed(MultiEdge::eEdgeAgent::AgentLLM, areg::ResultType::RequestInvalid);
    }
}

void AgentConsumer::response_ProcessVideo(uint32_t sessionId, uint32_t agentId, const areg::SharedBuffer& dataVideo)
{
    LOG_SCOPE(multiedge_edgedevice_AgentConsumer, response_ProcessVideo);
    ASSERT(agentId == mConsumerId);

    if (agentId == mConsumerId)
    {
        LOG_DBG("Received video reply, sessionId: %u, agentId: %u", sessionId, agentId);
        emit signalVideoProcessed(sessionId, dataVideo);
    }
    else
    {
        LOG_ERR("Received video reply, but agentId does not match, sessionId: %u, agentId: %u", sessionId, agentId);
        emit signalAgentProcessingFailed(MultiEdge::eEdgeAgent::AgentVLM, areg::ResultType::RequestInvalid);
    }
}

void AgentConsumer::request_ProcessText_failed(areg::ResultType FailureReason)
{
    LOG_SCOPE(multiedge_edgedevice_AgentConsumer, request_ProcessText_failed);
    LOG_ERR("Failed to process text, reason: %s", areg::as_string(FailureReason));
    emit signalAgentProcessingFailed(MultiEdge::eEdgeAgent::AgentLLM, FailureReason);
}

void AgentConsumer::request_ProcessVideo_failed(areg::ResultType FailureReason)
{
    LOG_SCOPE(multiedge_edgedevice_AgentConsumer, request_ProcessVideo_failed);
    LOG_ERR("Failed to process video, reason: %s", areg::as_string(FailureReason));
    emit signalAgentProcessingFailed(MultiEdge::eEdgeAgent::AgentVLM, FailureReason);
}
