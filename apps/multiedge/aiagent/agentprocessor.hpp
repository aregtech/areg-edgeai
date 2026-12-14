#ifndef MULTIEDGE_AIAGENT_AGENTPROCESSOR_HPP
#define MULTIEDGE_AIAGENT_AGENTPROCESSOR_HPP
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
 *  \file        multiedge/aiagent/agentprocessor.hpp
 *  \ingroup     Areg Edge AI, Edge Device
 *  \author      Artak Avetyan
 *  \brief       Edge AI Agent worker thread consumer object to process LLM.
 *
 ************************************************************************/

 /************************************************************************
  * Includes
  ************************************************************************/

#include "areg/base/areg_global.h"
#include "areg/component/WorkerThreadConsumer.hpp"
#include "areg/component/EventTemplate.hpp"
#include "areg/base/SharedBuffer.hpp"
#include "llama.h"

class AgentProvider;

//////////////////////////////////////////////////////////////////////////
// AgentProcessorEventData event data class declaration
//////////////////////////////////////////////////////////////////////////

class AgentProcessorEventData
{
public:
    enum eAction
    {
          ActionUnknown
        , ActionProcessText
        , ActionProcessVideo
        , ActionReplyText
        , ActionReplyVideo
        , ActionActivateModel
        , ActionModelActivated
        , ActionTemperature
        , ActionSetLimits
    };

public:
    AgentProcessorEventData(void);
    AgentProcessorEventData(AgentProcessorEventData::eAction action, const areg::String& modelPath);
    AgentProcessorEventData(AgentProcessorEventData::eAction action, float temperature, float probability);
    AgentProcessorEventData(AgentProcessorEventData::eAction action, uint32_t sessionId, const areg::String& prompt, const areg::SharedBuffer& video);
    AgentProcessorEventData(AgentProcessorEventData::eAction action, uint32_t sessionId, const areg::String& prompt);
    AgentProcessorEventData(AgentProcessorEventData::eAction action, uint32_t maxText, uint32_t maxTokens, uint32_t maxBatch, uint32_t maxThreads);
    AgentProcessorEventData(const AgentProcessorEventData& data);
    AgentProcessorEventData(AgentProcessorEventData&& data) noexcept;
    ~AgentProcessorEventData(void) = default;

public:
    AgentProcessorEventData& operator = (const AgentProcessorEventData& data);

    AgentProcessorEventData& operator = (AgentProcessorEventData&& data) noexcept;

    inline AgentProcessorEventData::eAction getAction(void) const;
    
    inline areg::SharedBuffer& getData(void);

    inline const areg::SharedBuffer& getData(void) const;

    inline void reset(void);

private:
    eAction         mAction;
    areg::SharedBuffer mData;
};

AREG_DECLARE_EVENT(AgentProcessorEventData, AgentProcessorEvent, AgentProcessorEventConsumer);

//////////////////////////////////////////////////////////////////////////
// AgentProcessor class declaration
//////////////////////////////////////////////////////////////////////////

class AgentProcessor    : public areg::WorkerThreadConsumer
                        , public AgentProcessorEventConsumer
{
public:
    static constexpr uint32_t MAX_CHARS         { 4096u };
    static constexpr uint32_t MIN_CHARS         { 128u  };
    static constexpr uint32_t DEF_CHARS         { 1024u };
    
    static constexpr uint32_t MAX_BATCHING      { 1024u };
    static constexpr uint32_t MIN_BATCHING      { 128u  };
    static constexpr uint32_t DEF_BATCHING      { 512u  };
    
    static constexpr uint32_t MAX_TOKENS        { 1024u };
    static constexpr uint32_t MIN_TOKENS        { 64u   };
    static constexpr uint32_t DEF_TOKENS        { 512u  };
    
    
    static constexpr uint32_t MAX_THREADS       { 12u   };
    static constexpr uint32_t MIN_THREADS       { 2u    };
    static constexpr uint32_t DEF_THREADS       { 8u    };
    
    
    static constexpr float    MAX_TEMPERATURE   { 1.20f };
    static constexpr float    MIN_TEMPERATURE   { 0.00f };
    static constexpr float    DEF_TEMPERATURE   { 0.10f };
    
    static constexpr float    MAX_PROBABILITY   { 0.20f };
    static constexpr float    MIN_PROBABILITY   { 0.00f };
    static constexpr float    DEF_PROBABILITY   { 0.08f };

public:
    AgentProcessor(void);
    virtual ~AgentProcessor(void) = default;
    
public:
    
    static uint32_t optThreadCount(void);
    
    static uint32_t defThreadCount(void);
    
protected:

/************************************************************************/
// IEWorkerThreadConsumer overrides
/************************************************************************/

    /**
     * \brief   Triggered by Worker Thread when starts running.
     *          Make initializations and add event consumers in this
     *          method to start receiving events.
     * \param   workThread      The Worker Thread object to notify startup
     * \param   masterThread    The component thread, which owns worker thread.
     **/
    virtual void register_event_consumers(areg::WorkerThread& workThread, areg::ComponentThread& masterThread) override;

    /**
     * \brief   Triggered by Worker Thread when stops running.
     *          Make cleanups and remove event consumers in this
     *          method to stop receiving events.
     * \param   workThread  The Worker Thread object to notify stop
     **/
    virtual void unregister_event_consumers(areg::WorkerThread& workThread) override;

    /**
     * \brief  Override operation. Implement this function to receive events and make processing
     * \param  data    The data, which was passed as an event.
     **/
    virtual void process_event(const AgentProcessorEventData& data) override;
    
private:
    areg::String process_text(const areg::String& prompt);
    
    /**
     * \brief   Activates or loads the LLM model to be used by the agent.
     *
     * This function prepares the internal LLM context for inference using the
     * model specified by \a modelPath. It may release any previously loaded
     * model and update the internal state (e.g. model path, context handle
     * and related parameters) to reflect the newly activated model.
     *
     * \param   modelPath   Filesystem path to the LLM model to activate.
     *
     * \return  A status or informational string related to the activation
     *          operation (for example, the effective model path or error
     *          description).
     **/
    areg::String activate_model(const areg::String& modelPath);
    
    //!< Releases the currently active LLM model and associated context.
    void freeModel();
    
    inline AgentProcessor& self();
    
private:
    areg::ComponentThread*  mCompThread;
    uint32_t                mSessionId;
    uint32_t                mUserId;
    areg::String            mModelPath;
    llama_model_params      mModelParams;

    uint32_t                mTextLimit;
    uint32_t                mTokenLimit;
    uint32_t                mBatching;
    uint32_t                mThreads;
    float                   mTemperature;
    float                   mProbability;

    llama_model*            mLLMModel;
};

//////////////////////////////////////////////////////////////////////////
// Inline methods
//////////////////////////////////////////////////////////////////////////

inline AgentProcessorEventData::eAction AgentProcessorEventData::getAction(void) const
{
    return mAction;
}

inline areg::SharedBuffer& AgentProcessorEventData::getData(void)
{
    return mData;
}

inline const areg::SharedBuffer& AgentProcessorEventData::getData(void) const
{
    return mData;
}

inline void AgentProcessorEventData::reset(void)
{
    mAction = ActionUnknown;
    mData.invalidate();
}

#endif // MULTIEDGE_AIAGENT_AGENTPROCESSOR_HPP
