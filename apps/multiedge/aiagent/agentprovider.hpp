#ifndef MULTIEDGE_AIAGENT_AGENTPROVIDER_HPP
#define MULTIEDGE_AIAGENT_AGENTPROVIDER_HPP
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
 *  \file        multiedge/aiagent/agentprovider.hpp
 *  \ingroup     Areg Edge AI, AI Multi Edge Device Agent
 *  \author      Artak Avetyan
 *  \brief       Edge AI Agent service provider.
 *
 ************************************************************************/

/************************************************************************
 * Includes
 ************************************************************************/

#include "areg/base/areg_global.h"
#include "areg/component/Component.hpp"
#include "areg/component/Model.hpp"
#include "multiedge/resources/MultiEdgeProviderBase.hpp"
#include <QObject>
#include "multiedge/aiagent/agentprocessor.hpp"

class AIAgent;

class AgentProvider : public QObject
                    , public areg::Component
                    , public MultiEdgeProviderBase
                    , protected AgentProcessorEventConsumer
{
    Q_OBJECT

private:
    struct sTextPrompt
    {
        areg::SessionID sessionId{ 0 };
        uint32_t    agentSession{0};
        uint32_t    agentId{0};
        areg::String prompt{};
    };

    using ListSession = std::vector<sTextPrompt>;

    enum eAgentState
    {
          StateReady
        , StateBusy
    };
//////////////////////////////////////////////////////////////////////////
// Internal types, constants and static methods
//////////////////////////////////////////////////////////////////////////
public:

    //!< Returns pointer to the this service provider object.
    static AgentProvider* getService(void);
    
    /**
     * \brief   Activates or switches the AI model used by the agent service.
     * \param   modelPath   File system path or identifier of the model to activate.
     **/
    static void activateModel(const QString & modelPath);

    /**
     * \brief   Sets the temperature parameter for the AI model.
     * \param   newTemp     The new temperature value to set.
     * \param   newMinP     The new minimum probability value to set.
     **/
    static void setTemperature(float newTemp, float newMinP);
    
public:
    AgentProvider(const areg::ComponentEntry& entry, areg::ComponentThread& owner);
    virtual ~AgentProvider(void) = default;

//////////////////////////////////////////////////////////////////////////
// MultiEdge Interface Requests
//////////////////////////////////////////////////////////////////////////
public:

    /**
     * \brief   Request call.
     *          The request sent by edge device to process the text.
     * \param   sessionId   A unique ID of the session to distinguish the requests. The ID is sent back by the response.
     * \param   agentId     The ID of edge device. It is sent back to the edge device to confirm target device that the request is processed.
     * \param   textProcess The text to process.
     * \see     responseProcessText
     **/
    virtual void request_ProcessText(uint32_t sessionId, uint32_t agentId, const areg::String& textProcess) override;

    /**
     * \brief   Request call.
     *          Process a video data
     * \param   sessionId   An ID set by edge device to process video. The ID is unique on edge device side.
     * \param   agentId     The ID of edge device. It is sent back to the edge device to confirm target device that the request is processed.
     * \param   cmdText     A command as a string to request to process video data.
     * \param   dataVideo   A binary buffer of video data to process.
     * \see     responseProcessVideo
     **/
    virtual void request_ProcessVideo(uint32_t sessionId, bool agentId, const areg::String& cmdText, const areg::SharedBuffer& dataVideo) override;

protected:

    /**
     * \brief   Returns pointer to Worker Thread Consumer object identified
     *          by consumer name and if needed, by worker thread name.
     *          This function is triggered, when component is initialized and
     *          worker threads should be created.
     * \param   consumerName        The name of worker thread consumer object to identify
     * \param   workerThreadName    The name of worker thread, which consumer should return
     * \return  Return valid pointer if worker thread has assigned consumer.
     **/
    virtual areg::WorkerThreadConsumer* worker_thread_consumer(const areg::String& consumerName, const areg::String& workerThreadName) override;

    /**
     * \brief   This function is called when worker thread is started.
     *          Override this function to perform additional operations
     *          when worker thread is started.
     * \param   consumer        The worker thread consumer object
     * \param   workerThread    The worker thread, which is started.
     **/
    virtual void notify_thread_started(areg::WorkerThreadConsumer& consumer, areg::WorkerThread& workerThread) override;

    /**
     * \brief  Override operation. Implement this function to receive events and make processing
     * \param  data    The data, which was passed as an event.
     **/
    virtual void process_event(const AgentProcessorEventData& data) override;

protected:
/************************************************************************/
// StubBase overrides. Triggered by Component on startup.
/************************************************************************/

    /**
     * \brief   This function is triggered by Component when starts up.
     *          Overwrite this method and set appropriate request and
     *          attribute update notification event listeners here
     * \param   holder  The holder component of service interface of Stub,
     *                  which started up.
     **/
    virtual void startup_service_interface(areg::Component& holder) override;

    /**
     * \brief   This function is triggered by Component when shuts down.
     *          Overwrite this method to remove listeners and stub cleanup
     * \param   holder  The holder component of service interface of Stub,
     *                  which shuts down.
     **/
    virtual void shutdown_service_interface(areg::Component& holder) noexcept override;

signals:
    
    void signalServiceStarted(bool isStarted);
    
    void signalEdgeAgent(MultiEdge::eEdgeAgent newValue);
    
    void signalActiveModelChanged(QString modelName);
    
    void signalQueueSize(uint32_t queueSize);

    void signalTextRequested(uint32_t sessionId, uint32_t seqId, uint32_t id, QString question, uint64_t stamp);

    void signalTextProcessed(uint32_t sessionId, uint32_t seqId, uint32_t id, QString reply, uint64_t stamp);

private:

    inline AgentProvider& self(void);
    
    inline void _activateModel(const QString& modelPath);
    
private:
    AIAgent*        mAIAgent;
    eAgentState     mAgentState;
    ListSession     mListSessions;
    areg::WorkerThread* mWorkerThread;
    AgentProcessor  mAgentProcessor;
};

#endif // MULTIEDGE_AIAGENT_AGENTPROVIDER_HPP
